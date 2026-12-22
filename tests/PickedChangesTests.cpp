// 0.12.0 (WP38), the four changes the owner picked from the layout draft's question pages: the VA card's order (Q4 B),
// the master effects in their own lane under Filter env (Q7 B), Mode, Voices, Glide and Bend on the closed lid's
// Voices lane only (Q5 C), and the Arp on the closed lid narrow when off, six knobs when on, the whole Arp behind its
// side tab (Q6 B). Groups "WP38: ..." and the pictures "PanelSnapshot (0.12.0, WP38)" (panel-wp38-*.png beside the
// test program, Ice first, then -fresh). Processors and editors on the heap, each check in a member function of its own
// (MSVC Debug frames).
// 0.25.0 (D604, the designer's "Consolidate master stuff"): no lid. The closed lid's lanes are the Play view's (Arp,
// Chord, Voices across the panel, all fourteen Arp knobs always in view, pale while the arp is off; the narrow Arp, its
// side tab and the raised whole Arp went); the tab row is the bar's left plate (Layer A and B, Matrix, Copy to B; Balance,
// Detune and Spread are the top card's sliders, Own arp is in the Arp's head, the other layer's box went). "The lid
// closed" in this file is the Play view shown with the Editor hidden.
// 0.32.0 (D647): the navigation row (Copy to B gone), the Arp lane 1000 alone on the first row, the Voices 432 (no A | B:
// it shows the layer picked in the navigation row) and the Chord 293 on the second; the VA card's › widens it, then
// opens its full view; the effects rows laid out once as a load leaves them, then held.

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
#include "plugin/panel/Editor.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/TopLayout.h"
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

    /** A sound in a panel of the look (1 Ice, 0 Fresh), Controls shown, and the Editor on layer A's tab with Play hidden
        (`lidOpen`) or Play shown with the Editor hidden (0.25.0, D604: the closed lid's lanes are the Play view's). */
    std::unique_ptr<Opened> open(int look, const juce::String& sound, bool lidOpen, bool withTypical)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            auto& board = o->panel->board();
            const auto& view = o->synth->getViewState();
            board.setSkin(look, true);
            if (withTypical)
                typical(*o->synth);
            if (! view.macrosShown())
                board.toggleMacros();
            (void) o->panel->clickForMcp("tab.layerA"); // shows the Editor on layer A when it is hidden
            if (view.lidOpen != lidOpen)
                board.toggleLid();
            if (view.playOpen == lidOpen)
                board.togglePlay();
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

    juce::RangedAudioParameter* soundArpSwitch(SynthAudioProcessor& synth)
    {
        return synth.getValueTreeState().getParameter(ids::arpEnabled); // 0.29.0: the only arp
    }

    /** The sound's arp switched by the host, as a DAW's automation does. */
    void hostSwitchesArp(SynthAudioProcessor& synth, bool on)
    {
        if (auto* p = soundArpSwitch(synth))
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

    // 0.29.0 (the designer's note of 20 December): the Arp's eleven knobs in one row, Euclid a switch between Offset and
    // the loops
    const char* const arpNames[] { "rate", "pattern", "octaves", "gate", "swing", "chance", "rotation", "steps", "pulses",
                                   "noteSteps", "notePulses" };
    /** Each one's middle on the Arp card (ArpBox.cpp's arpKnobX), its y the card's 27. */
    // 0.31.0 (D640): 36 further right, after the Layers' buttons; 0.32.0 (D647): 74, after the Plays switch
    const float arpCardX[] { 221.0f, 275.0f, 329.0f, 383.0f, 437.0f, 491.0f, 545.0f, 704.0f, 758.0f, 848.0f, 902.0f };

    /** The Play lanes' top with Controls shown: 10 under the pinned row (376). */
    constexpr float playTop = coolsynth::panel::closedLid::lanesTop;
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
        // 0.28.0 (D630): the Sample line keeps Level after Sample, Start, End, Loop, as VA keeps its Level
        if (const auto* sample = mk::find(mk::Kind::source, "Sample"); expect(sample != nullptr, "Sample's line"), sample != nullptr)
        {
            juce::StringArray then;
            for (const char* k : sample->then)
                if (k != nullptr)
                    then.add(k);
            expectEquals(then.joinIntoString(","), juce::String("Level"));
        }
        for (const auto& line : mk::table())
            if (juce::String(line.type) != "VA" && juce::String(line.type) != "Sample")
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

        // 0.32.0 (D647): the › widens the card by four knobs while its row has room, then opens its full view; there its
        // switches and stepped choices stand in the head line, the knobs below in the card's order
        beginTest("The full view: all fourteen in that order, the switches and choices in its head");
        for (int i = 0; i < 4 && board.rack().unfolded().source() == nullptr; ++i)
        {
            expect(panel.clickForMcp("card.A.G1.grow").startsWith("Clicked"), "the › clicked");
            panel.frameNow();
        }
        expect(board.rack().unfolded().source() != nullptr, "its full view open");
        int next = 1;
        juce::StringArray inHead;
        for (int k = 1; k <= names.size(); ++k)
        {
            if (board.map().find("card.A.G1.opened.head." + names[k - 1].removeCharacters(" ")) != nullptr)
            {
                inHead.add(names[k - 1]);
                continue;
            }
            auto* knob = dynamic_cast<Knob*>(board.map().find("card.A.G1.opened.knob." + juce::String(next)));
            expect(knob != nullptr && knob->parameter() != nullptr && knob->parameter()->getParameterID() == idsInOrder[k - 1],
                   "full view knob " + juce::String(next) + " is " + names[k - 1] + ": " + (knob != nullptr ? knob->name : juce::String("none")));
            ++next;
        }
        logMessage("in the full view's head: " + inHead.joinIntoString(", ") + "; " + juce::String(next - 1) + " knobs below");
        expect(board.map().find("card.A.G1.opened.knob." + juce::String(next)) == nullptr, "no knob past the fourteen");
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
        if (a.getWidth() == 68) // 0.29.0 (D634): folded 68 (was 58)
            return 0;
        const int w = a.getWidth() - 80 - 21; // WP40: 80 + 54 a knob + 21
        return w % 54 == 0 ? w / 54 : -1;
    }

    void places(picked::Opened& o)
    {
        using namespace picked;
        auto& board = o.panel->board();
        // 0.14.0 (WP40, D566): the cards 6 after the strips, the right lane at 906; 0.25.0 (D604): the strips at 20 and 902
        beginTest("The layer's effects from 48, the master's from 930 under Filter env, the strips at 20 and 902");
        effects(*o.synth, false, 2);
        effects(*o.synth, true, 2);
        o.panel->frameNow();
        expectEquals(areaOf(board, "card.A.I1").getX(), 48, "I1 at 48");
        expectEquals(areaOf(board, "card.M.F1").getX(), 930, "F1 at 930");
        expectEquals(areaOf(board, "card.M.F1").getY(), areaOf(board, "card.A.I1").getY(), "on the layer's cards' top");
        const auto eg = areaOf(board, "card.A.EG");
        expectEquals(areaOf(board, "card.M.F1").getX(), eg.getX(), "under the EG card's x");
        const auto parts = drawnOnBoard(board);
        const auto master = drawn(parts, "label", "Master fx");
        expect(master.has_value(), "the Master effects strip drawn");
        if (master.has_value())
        {
            expectEquals(master->getX(), 902.0f, "the strip at 902");
            expectEquals(master->getWidth(), 22.0f, "22 wide, joined");
            expectEquals(master->getY(), static_cast<float>(areaOf(board, "card.A.I1").getY() - 7), "the lane's top, 7 over the cards (0.33.0)");
        }
        expect(! drawn(parts, "label idle", "Master fx").has_value(), "two master effects on: not grey");
    }

    void fitOf(picked::Opened& o, bool master, int count)
    {
        using namespace picked;
        auto& board = o.panel->board();
        effects(*o.synth, master, count);
        // 0.32.0 (D647): the row laid out as a load lays it out (each row once; after that only clicks change a card)
        o.synth->getViewState().cardSizes.clear();
        o.synth->getViewState().touchedCards.clear();
        o.panel->frameNow();
        o.panel->frameNow();
        const juce::String lane = master ? "the master's lane" : "the layer's lane";
        beginTest(lane + " with " + juce::String(count) + " effects: inside the lane, 6 apart, the \"+\" after them");
        // 0.25.0 (D604); 0.31.0 (D641): five or six master effects lay the row out in halves, the master's from 672
        const float left = master ? (count > 4 ? 672.0f : 930.0f) : 48.0f, right = master ? 1254.0f : 888.0f;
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
        // 0.32.0 (D647, Rack's loadLayout): the old rule's fixed cases (two layer effects 6 and 5, three 3 each; two master
        // effects one of 2 knobs and one folded by the lane) went with it. As loaded, every card is at four knobs, or all
        // it has; what does not fit folds from the right; then from the left each card takes one more in turn. So a
        // folded card has no open card after it, and every card is folded or a whole card on the knobs' measure
        juce::StringArray said;
        for (int k : knobs)
            said.add(juce::String(k));
        bool foldedSeen = false, openAfterFolded = false;
        for (int k : knobs)
        {
            expect(k >= 0, lane + ": a card folded or on the knobs' measure: " + said.joinIntoString(", "));
            openAfterFolded = openAfterFolded || (foldedSeen && k > 0);
            foldedSeen = foldedSeen || k == 0;
        }
        expect(! openAfterFolded, lane + ": the cards fold from the right: " + said.joinIntoString(", "));
        if (! master && count == 2)
            expect(knobs.size() == 2 && knobs[0] >= 4 && knobs[1] >= 4, "two layer effects: both open, four knobs or more: " + said.joinIntoString(", "));
    }

    void strip(picked::Opened& o)
    {
        using namespace picked;
        auto& board = o.panel->board();
        beginTest("The Master effects strip grey with no master effect on, coloured with one; the old upright tab gone");
        effects(*o.synth, true, 0);
        o.panel->frameNow();
        auto parts = drawnOnBoard(board);
        expect(drawn(parts, "label idle", "Master fx").has_value(), "grey with none");
        const auto plus = areaOf(board, "add.master");
        expectEquals(plus.getX(), 930, "\"+ Add a master effect\" at the lane's card place");
        effects(*o.synth, true, 1);
        o.panel->frameNow();
        parts = drawnOnBoard(board);
        expect(! drawn(parts, "label idle", "Master fx").has_value(), "coloured with one on");
        int masterLabels = 0;
        for (const auto& p : parts)
            masterLabels += p.kind == "label" && p.text == "Master fx" ? 1 : 0;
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

        // 0.25.0 (D604): the tab row is the bar's left plate, Layer A and B joined 1 apart, Matrix 8 after, Copy to B 8 after
        // that (94 wide); Balance, Detune and Spread went to the top card's sliders, Own arp to the Arp lane's head, the
        // other layer's box went (Editor.h). 0.32.0 (D647): the navigation row, Copy to B gone
        beginTest("No tab.mode, tab.voices, tab.glide, tab.bend, tab.other; the layers and the Matrix in a row, the plates before the sound's");
        for (const char* gone : { "tab.mode", "tab.voices", "tab.glide", "tab.bend", "tab.other" })
            expect(board.map().find(gone) == nullptr, juce::String(gone) + " gone");
        expect(panel.clickForMcp("tab.mode", 0.5).startsWith("Nothing called"), "the MCP says so");
        // 0.32.0 (D647): the navigation row: Layer A and B joined on the first plate, Matrix on its own plate 12 after it
        // (5 + 12 + 5 from Layer B); Copy to B went into the layer button's menu
        const auto a = areaOf(board, "tab.layerA"), b = areaOf(board, "tab.layerB"), matrix = areaOf(board, "tab.matrix");
        logMessage("Layer A " + a.toString() + ", Layer B " + b.toString() + ", Matrix " + matrix.toString());
        namespace tl = coolsynth::panel::topLayout;
        expectEquals(a.getX(), juce::roundToInt(tl::navLeft + tl::barPad), "Layer A 5 into the plate (0.33.0: in the title bar from 201)");
        expectEquals(b.getX(), a.getRight() + 1, "Layer B joined to Layer A, 1 apart");
        expectEquals(matrix.getX(), b.getRight() + juce::roundToInt(2.0f * tl::barPad + tl::navGroupGap), "Matrix on the next plate, 22 after Layer B");
        expect(board.map().find("tab.copy") == nullptr, "no Copy to B button");
        for (const auto& r : { a, b, matrix })
        {
            expectEquals(r.getY(), juce::roundToInt(tl::buttonTop), "on the row's button line: " + r.toString());
            expectEquals(r.getHeight(), juce::roundToInt(tl::buttonHeight), "28 high: " + r.toString());
        }
        plateClear(board, "the row");
        // the three sliders that left the row: on the top card's sliders' row, under the navigation row (0.32.0)
        for (const char* n : { "tab.balance", "tab.detune", "tab.spread" })
        {
            const auto r = areaOf(board, n);
            expect(! r.isEmpty() && r.getY() >= juce::roundToInt(tl::platesBottom) && r.getBottom() <= juce::roundToInt(tl::cardBottom),
                   juce::String(n) + " on the top card's sliders' row: " + r.toString());
        }

        // the other layer's box and its sound's name went (D604): Solo's tag stays inside its tab and the plate
        beginTest("Solo on layer A: the tags inside their tabs, nothing overlaps, the plate before the middle one");
        expect(panel.clickForMcp("tab.layerA.menu").startsWith("Clicked"));
        expect(panel.clickForMcp("tab.layerA.menu.Solo").startsWith("Clicked"));
        panel.frameNow();
        panel.frameNow();
        plateClear(board, "Solo on A");
        const auto parts = drawnOnBoard(board);
        const auto solo = drawn(parts, "tag", "Solo"), muted = drawn(parts, "tag", "Muted");
        expect(solo.has_value() && areaOf(board, "tab.layerA").toFloat().contains(*solo), "Solo inside Layer A's tab");
        expect(muted.has_value() && areaOf(board, "tab.layerB").toFloat().contains(*muted), "Muted inside Layer B's tab");
        expect(panel.clickForMcp("tab.layerA.menu").startsWith("Clicked"));
        expect(panel.clickForMcp("tab.layerA.menu.Solo").startsWith("Clicked"), "Solo off again");
        panel.frameNow();
    }

private:
    void plateClear(coolsynth::panel::Board& board, const juce::String& when)
    {
        using namespace picked;
        namespace tl = coolsynth::panel::topLayout;
        juce::Array<juce::Rectangle<int>> all;
        juce::StringArray named;
        for (const char* n : { "tab.layerA", "tab.layerB", "tab.matrix" }) // 0.32.0: tab.copy went
        {
            all.add(areaOf(board, n));
            named.add(n);
        }
        for (int i = 0; i < all.size(); ++i)
            for (int j = i + 1; j < all.size(); ++j)
                expect(! all[i].intersects(all[j]), when + ": " + named[i] + " " + all[i].toString() + " and " + named[j] + " " + all[j].toString());
        // the plate as drawn (the editor's section starts at the strip's foot): its buttons inside, its right before the
        // middle plate's left
        // 0.33.0 (D651): the plates in the title bar, placed where the layer buttons are drawn; their end before the tempo
        auto& editor = board.editor();
        const auto plate = editor.plateArea() + (areaOf(board, "tab.layerA").getPosition().toFloat() - editor.buttonArea(coolsynth::panel::Editor::layerA).getPosition());
        for (int i = 0; i < all.size(); ++i)
            expect(plate.contains(all[i].toFloat()), when + ": " + named[i] + " inside the plate " + plate.toString());
        expect(plate.getRight() < static_cast<float>(areaOf(board, "tempo").getX()), when + ": the plates " + plate.toString() + " before the tempo at "
               + areaOf(board, "tempo").toString());
    }
};

static PickedTabRowTests pickedTabRowTests;

// ---- Q5 C: the Voices lane ------------------------------------------------------------------------------------------

class PickedVoicesLaneTests final : public juce::UnitTest
{
public:
    PickedVoicesLaneTests() : juce::UnitTest("WP38: the Voices lane on the closed lid", "Interface") {} // 0.25.0: the Play view's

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
        // 0.18.0 (WP42): his order, the Arp, the Chord, then the Voices, 10 apart; 0.25.0 (D604): the Play view's lanes
        // across the panel, the Voices lane ending on 1260, 10 under the pinned row (376)
        // 0.29.0 (the designer's note of 20 December): the second row, 10 under the Arp lane, 566 wide; the layer's Arp
        // switch, then Mode, Voices, Glide, Bend, Accent, Threshold and Slide 54 apart from the card's 168
        // 0.31.0 (D640): the Arp switch left the lane: 518 wide, the knobs from the card's 120
        // 0.32.0 (D647): its A | B went (it shows the layer picked in the navigation row): 432 wide, the knobs from the
        // card's 34; the Chord in the second row, 10 after it
        beginTest("The lane 20 to 452 under the Arp, its knobs 54 apart from the card's 34 on the card's 27; the Chord 10 after it");
        namespace lid = coolsynth::panel::closedLid;
        const auto lane = areaOf(board, "lane.voices");
        const int top = juce::roundToInt(playTop);
        expect(lane == juce::Rectangle<int>(20, top + 114, juce::roundToInt(lid::voicesWidth), 104), "the lane: " + lane.toString()); // 0.33.0: rows of 104
        expectEquals(areaOf(board, "lane.arp").getBottom() + 10, lane.getY(), "10 under the Arp");
        expectEquals(lane.getRight() + 10, areaOf(board, "lane.chord").getX(), "the Chord 10 after the Voices");
        expectEquals(areaOf(board, "lane.chord").getY(), lane.getY(), "the Chord on the Voices' row");
        const char* four[] { "mode", "voices", "glide", "bend" };
        for (int i = 0; i < 4; ++i)
        {
            const auto c = centreOf(board, "closed.voices." + juce::String(four[i]));
            expectWithinAbsoluteError(c.x, 48.0f + 34.0f + 54.0f * static_cast<float>(i), 0.51f, juce::String(four[i]) + "'s x"); // the card at 20 + 28
            expectWithinAbsoluteError(c.y, playTop + 114.0f + 9.0f + 27.0f, 0.51f, juce::String(four[i]) + "'s y");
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
        for (const char* n : { "lane.voices", "closed.voices.mode", "closed.voices.voices", "closed.voices.glide", "closed.voices.bend" })
            expect(lineOf(screen, n).isNotEmpty(), juce::String(n) + " listed");
        // 0.32.0 (D647): its A | B went
        for (const char* n : { "closed.voices.layerA", "closed.voices.layerB" })
            expect(lineOf(screen, n).isEmpty() && o.panel->board().map().find(n) == nullptr, juce::String(n) + " gone");
    }

    void layers(picked::Opened& o)
    {
        using namespace picked;
        auto& panel = *o.panel;
        auto& board = panel.board();
        auto& state = o.synth->getValueTreeState();
        // 0.32.0 (D647): the lane's A | B went; it shows the layer picked in the navigation row (or by a click on the
        // strip's row letter, picture.A and picture.B, which keeps the Play view)
        beginTest("Layer B picked: the lane shows layer B's four and a knob sets layer B's setting; the Play view stays");
        if (o.synth->getInterfaceModel().layerEmpty(1))
        {
            board.addLayerB();
            board.showPair(false);
            panel.frameNow();
        }
        const auto glideA = pv::voiceParameterId(pv::Part::a, "glide"), glideB = pv::voiceParameterId(pv::Part::b, "glide");
        const float aBefore = state.getParameter(glideA)->getValue();
        expect(panel.clickForMcp("picture.B").startsWith("Clicked"), "picture.B clicked");
        panel.frameNow();
        expectEquals(board.arpBox().voicesLayer(), 1, "the lane on layer B");
        expect(o.synth->getViewState().playOpen, "the Play view still shown");
        auto* k = dynamic_cast<Knob*>(board.map().find("closed.voices.glide"));
        expect(k != nullptr && k->parameter() != nullptr && k->parameter()->getParameterID() == glideB, "Glide is B's");
        expect(panel.clickForMcp("closed.voices.glide", 0.6).startsWith("Clicked"));
        expectWithinAbsoluteError(state.getParameter(glideB)->getValue(), 0.6f, 0.01f, "B's Glide set");
        expectWithinAbsoluteError(state.getParameter(glideA)->getValue(), aBefore, 1.0e-6f, "A's Glide untouched");
        expect(panel.clickForMcp("closed.voices.voices", 0.0).startsWith("Clicked"));
        expect(state.getParameter(pv::playParameterId(pv::Part::b, "voices"))->getValue() < 0.01f, "B's Voices to its least");
        expect(lineOf(panel.describeForMcp(true), "lane.voices").contains("Layer B"), "the lane says Layer B: " + lineOf(panel.describeForMcp(true), "lane.voices"));
        expect(panel.clickForMcp("picture.A").startsWith("Clicked"), "picture.A clicked");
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
    // 0.25.0 (D604): the Play view's Arp, all fourteen in view; the narrow Arp, the six and the side tab went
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
        noSideTab(*o);
        loads(*o);
    }

private:
    /** 0.29.0: the Arp from 20, 905 wide whatever the arp does, the Chord 272 10 after it; the Voices 566 in the second
        row, 10 under them. 0.31.0 (D640): the Arp 941 with its Layers, the Voices 518 without its Arp switch. 0.32.0
        (D647, ClosedLid.h): the Arp 1000 (the Plays switch and its side column) alone on the first row; the Voices 432
        (its A | B gone) and the Chord 293 10 after it on the second. */
    void lanesAddUp(coolsynth::panel::Board& board, const juce::String& when)
    {
        using namespace picked;
        namespace lid = coolsynth::panel::closedLid;
        const auto arp = areaOf(board, "lane.arp"), voices = areaOf(board, "lane.voices"), chord = areaOf(board, "lane.chord");
        expectEquals(arp.getX(), 20, when + ": the Arp from 20");
        expectEquals(arp.getWidth(), juce::roundToInt(lid::arpWidth), when + ": the Arp lane's width");
        expectEquals(arp.getY(), juce::roundToInt(playTop), when + ": the lanes 10 under the pinned row");
        expectEquals(chord.getWidth(), juce::roundToInt(lid::chordWidth), when + ": the Chord lane's width");
        expectEquals(voices.getWidth(), juce::roundToInt(lid::voicesWidth), when + ": the Voices lane's width");
        expectEquals(voices.getRight() + 10, chord.getX(), when + ": the Chord 10 after the Voices");
        expectEquals(chord.getY(), voices.getY(), when + ": the Chord on the Voices' row");
        expectEquals(voices.getX(), 20, when + ": the Voices from 20");
        expectEquals(arp.getBottom() + 10, voices.getY(), when + ": Voices 10 under the Arp");
    }

    /** All eleven in view, on or off (pale while the arp is off), and Hold and Euclid with them. */
    void allInView(coolsynth::panel::Board& board, const juce::String& when)
    {
        using namespace picked;
        for (const char* n : arpNames)
            expect(shownOn(board.map().find("arp." + juce::String(n)), &board), when + ": arp." + n + " in view");
        expect(shownOn(board.map().find("arp.latch"), &board), when + ": Hold");
        expect(shownOn(board.map().find("arp.rhythm"), &board), when + ": Euclid");
    }

    void onAndOff(picked::Opened& o)
    {
        using namespace picked;
        auto& panel = *o.panel;
        auto& board = panel.board();
        beginTest("Basic Arp: the arp on, the lane 1000 with its eleven knobs in one row, Div first (0.32.0; 941 before)");
        expect(board.arpBox().arpOnShown(), "the arp on");
        lanesAddUp(board, "on");
        allInView(board, "on");
        // ArpBox.cpp: the card 28 into the lane and 6 down, the knobs on its arpKnobX, on its y 27
        const auto lane = areaOf(board, "lane.arp").toFloat();
        const float x0 = lane.getX() + 28.0f, row = lane.getY() + 9.0f + 27.0f; // 0.33.0: the card 9 down
        for (int i = 0; i < 11; ++i)
        {
            const auto c = centreOf(board, "arp." + juce::String(arpNames[i]));
            expectWithinAbsoluteError(c.x, x0 + arpCardX[i], 0.51f, juce::String("arp.") + arpNames[i] + "'s x");
            expectWithinAbsoluteError(c.y, row, 0.51f, juce::String("arp.") + arpNames[i] + "'s y");
        }
        const auto last = centreOf(board, "arp.notePulses");
        expect(last.x + 22.0f <= lane.getRight() - 6.0f, "the last ring inside the card: " + juce::String(last.x));
        expect(board.map().find("arp.screen") == nullptr, "the pattern screen gone (0.29.0)");

        // the lane keeps its width and its knobs, pale
        beginTest("Switched off (a click): the lanes as they were, all eleven in view, pale");
        expect(panel.clickForMcp("arp.on").startsWith("Clicked"));
        panel.frameNow();
        expect(! board.arpBox().arpOnShown(), "the arp off");
        lanesAddUp(board, "off");
        allInView(board, "off");
        expect(board.arpBox().says().contains("off, its settings pale"), "the PLAY line says the knobs are pale");
        expect(panel.describeForMcp(true).contains("off, its settings pale"), "read_screen's PLAY line says it");

        beginTest("Switched by the host: on, then off, each in one pass");
        hostSwitchesArp(*o.synth, true);
        panel.frameNow();
        expect(board.arpBox().arpOnShown(), "the host on");
        lanesAddUp(board, "the host on");
        allInView(board, "the host on");
        hostSwitchesArp(*o.synth, false);
        panel.frameNow();
        expect(! board.arpBox().arpOnShown(), "the host off");
        lanesAddUp(board, "the host off");
        hostSwitchesArp(*o.synth, true);
        panel.frameNow();
    }

    /** 0.25.0 (D604): the narrow Arp's side tab and the raised whole Arp went; their names left the map. */
    void noSideTab(picked::Opened& o)
    {
        auto& panel = *o.panel;
        auto& board = panel.board();
        beginTest("No side tab: closed.arp.grow, .more and .shrink gone");
        for (const char* gone : { "closed.arp.grow", "closed.arp.more", "closed.arp.shrink" })
            expect(board.map().find(gone) == nullptr, juce::String(gone) + " gone");
        expect(panel.clickForMcp("closed.arp.more").startsWith("Nothing called"), "the MCP says so");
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
            const bool plays = coolsynth::panel::arpIsOn(*o.synth);
            if (plays ? on >= 12 : off >= 6)
                continue;
            ++(plays ? on : off);
            const auto name = coolsynth::presets::getFactoryPreset(i).name;
            expect(board.arpBox().arpOnShown() == plays, name + ": the lane follows the arp");
            lanesAddUp(board, name);
            allInView(board, name);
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
        beginTest(which + ": the Play view's lanes share their top, their strips, their cards' top and the upper knob line");
        const auto parts = drawnOnBoard(board);
        // 0.25.0 (D604): the Play view's lanes, 10 under the pinned row (376) and 192 high
        const float top = playTop, bottom = playTop + coolsynth::panel::closedLid::laneHeight;
        std::vector<juce::Rectangle<float>> labels, lanes;
        for (const auto& p : parts)
        {
            if (p.kind == "label" && p.area.getY() >= top && p.area.getBottom() <= bottom)
                labels.push_back(p.area);
            if (p.kind == "lane" && p.area.getY() >= top && p.area.getBottom() <= bottom)
                lanes.push_back(p.area);
        }
        juce::StringArray said;
        for (const auto& l : labels)
            said.add(l.toString());
        logMessage(which + ": the strips " + said.joinIntoString(" | "));
        // 0.29.0: two rows, the Arp lane and under it the Voices, both from 20; the Chord on the Arp's row
        namespace lid = coolsynth::panel::closedLid;
        const auto arpLane = lid::arpLane(top), voicesLane = lid::voicesLane(top), chordLane = lid::chordLane(top);
        const auto labelIn = [&labels](juce::Rectangle<float> lane)
        {
            return std::find_if(labels.begin(), labels.end(), [lane](const auto& a) { return lane.expanded(1.0f).contains(a) && a.getX() < lane.getX() + 10.0f; });
        };
        const auto voicesLabel = labelIn(voicesLane), arpLabel = labelIn(arpLane), chordLabel = labelIn(chordLane);
        expect(voicesLabel != labels.end() && arpLabel != labels.end() && chordLabel != labels.end(), which + ": the Voices, Arp and Chord strips drawn");
        if (voicesLabel != labels.end() && arpLabel != labels.end() && chordLabel != labels.end())
        {
            expectEquals(voicesLabel->getY() - voicesLane.getY(), arpLabel->getY() - arpLane.getY(), which + ": each strip as far down its lane");
            expectEquals(voicesLabel->getHeight(), arpLabel->getHeight(), which + ": the strips' height");
            expectEquals(voicesLabel->getX(), arpLabel->getX(), which + ": the Voices strip under the Arp's");
            // 0.32.0 (D647): the Chord in the second row, after the Voices
            expectEquals(chordLabel->getY(), voicesLabel->getY(), which + ": the Chord strip on the Voices' line");
            expectEquals(chordLabel->getX() - chordLane.getX(), arpLabel->getX() - arpLane.getX(), which + ": each strip as far into its lane");
        }
        const auto rate = centreOf(board, "arp.rate"), mode = centreOf(board, "closed.voices.mode"), chord = centreOf(board, "chord.type");
        expectWithinAbsoluteError(mode.y - rate.y, 114.0f, 0.01f, which + ": Voices' knob line a row (104 and 10, 0.33.0) under the Arp's");
        expectWithinAbsoluteError(chord.y, mode.y, 0.01f, which + ": the Chord's knobs on the Voices' line");
        expect(board.map().find("closed.voices.layerA") == nullptr && board.map().find("closed.voices.layerB") == nullptr, which + ": the Voices' A | B gone (0.32.0)");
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
        // 0.32.0 (D647): as loaded, a master effect that cannot have four knobs in its lane folds; opened by hand, it
        // takes what the lane has, so its knob line can be measured
        if (areaOf(board, "card.M.F1").getWidth() == 68)
        {
            expect(o->panel->clickForMcp("card.M.F1.open").startsWith("Clicked"), which + ": F1 opened");
            o->panel->frameNow();
        }
        const auto parts = drawnOnBoard(board);
        const auto i1 = areaOf(board, "card.A.I1"), f1 = areaOf(board, "card.M.F1");
        expectEquals(f1.getY(), i1.getY(), which + ": the cards' top");
        expectEquals(f1.getHeight(), i1.getHeight(), which + ": the cards' height");
        const auto master = drawn(parts, "label", "Master fx");
        std::optional<juce::Rectangle<float>> layerStrip;
        for (const auto& p : parts)
            if (p.kind == "label" && p.area.getX() == 20.0f && std::abs(p.area.getY() - static_cast<float>(i1.getY() - 7)) < 0.6f) // WP40: the cards 6 in (7 since 0.33.0's taller lane); 0.25.0: the strip at 20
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
        // 0.25.0 (D604): open-2x is the main screen as the designer drew it (Controls, Editor and Keys shown): layer A two
        // VAs, the second on FM from the first, into a Ladder and LoFi, layer B a VA, the master's Reverb, three settings
        // pinned (as Release0250Tests' main picture); closed-on-2x, the closed lid's heir: Basic Arp with Play shown and
        // the Editor hidden. Each from a panel that has drawn nothing yet, its views set by the view switch's buttons
        const auto put = [](SynthAudioProcessor& synth, int layer, int section, int slot, const juce::String& type)
        {
            auto& model = synth.getInterfaceModel();
            const auto slots = model.slotsOf(section, layer);
            if (slot >= static_cast<int>(slots.size()))
                return;
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(slots[static_cast<std::size_t>(slot)].typeId)))
                model.setSlotType(layer, section, slot, juce::jmax(0, type.isEmpty() ? 0 : choice->choices.indexOf(type)));
        };
        const auto make = [&](const juce::String& sound, bool main, bool play, bool editor)
        {
            auto o = std::make_unique<Opened>();
            o->synth = std::make_unique<SynthAudioProcessor>();
            o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
            auto& view = o->synth->getViewState();
            view.cardSizes.clear();
            view.pinnedCards.clear();
            view.touchedCards.clear();
            view.modulatorRowFolded = false;
            view.macrosOpen = true;
            view.playOpen = play;
            view.lidOpen = editor;
            view.keysFolded = false;
            view.showTab(0);
            if (main)
            {
                auto& synth = *o->synth;
                const juce::StringArray sourcesA { "VA", "VA", "" }, shapersA { "Ladder", "", "" }, sourcesB { "VA", "", "" };
                for (int i = 0; i < 3; ++i)
                {
                    put(synth, 0, 0, i, sourcesA[i]);
                    put(synth, 0, 1, i, shapersA[i]);
                    put(synth, 1, 0, i, sourcesB[i]);
                    put(synth, 1, 1, i, {});
                }
                for (int i = 0; i < 6; ++i)
                {
                    put(synth, 0, 3, i, i == 0 ? juce::String("LoFi") : juce::String());
                    put(synth, 1, 3, i, {});
                    put(synth, 0, 3, 6 + i, i == 0 ? juce::String("Reverb") : juce::String());
                }
                if (auto* combine = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter("pA.g2.combine")))
                    combine->setValueNotifyingHost(combine->convertTo0to1(static_cast<float>(juce::jmax(0, combine->choices.indexOf("FM")))));
                if (auto* amount = synth.getValueTreeState().getParameter("pA.g2.amount"))
                    amount->setValueNotifyingHost(0.5f);
                int knob = 0;
                for (const auto* id : { "pA.p1.p1", "pA.p1.p2", "pA.i1.p1" })
                    if (synth.canPin(id))
                        synth.pinToKnob(id, knob++);
            }
            o->editor.reset(o->synth->createEditorAndMakeActive());
            o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
            if (o->panel != nullptr)
            {
                o->panel->board().setSkin(look, true);
                const auto toggle = [&o](bool shown, bool wanted, const char* name)
                {
                    if (shown != wanted)
                        (void) o->panel->clickForMcp(name);
                };
                toggle(view.macrosOpen, true, "view.controls");
                // 0.32.0 (D647): Play and Editor a pair: a click on the one wanted, never on the lit one to hide it
                if (play && ! view.playOpen)
                    (void) o->panel->clickForMcp("view.play");
                else if (editor && ! view.lidOpen)
                    (void) o->panel->clickForMcp("view.editor");
                toggle(! view.keysFolded, true, "view.keys");
                if (editor)
                    (void) o->panel->clickForMcp("tab.layerA");
                o->panel->board().pointAtForTesting(nullptr);
            }
            return o;
        };
        if (auto o = make("Basic Saw", true, false, true); o->panel != nullptr)
        {
            running(*o);
            const auto image = whole(*o->panel, 2.0f);
            expectEquals(image.getWidth(), 2560, "the main screen 2560 wide");
            savePicture(*this, image, "open-2x", look);
        }
        if (auto o = make("Basic Arp", false, true, false); o->panel != nullptr)
        {
            running(*o);
            expect(o->synth->getViewState().playOpen && ! o->synth->getViewState().lidOpen, "Play shown, the Editor hidden");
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
        // 0.25.0 (D604): the Play view with the Editor hidden; -arp-open went with the raised whole Arp
        beginTest("panel-wp38-closed-off, -closed-on, -voices (2x, layer A and B)");
        auto o = open(look, "Basic Arp", false, false);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        savePicture(*this, whole(panel), "closed-on", look);
        const auto lane = areaOf(board, "lane.voices").expanded(4);
        panel.frameNow();
        savePicture(*this, board.createComponentSnapshot(lane, true, 2.0f), "voices-a", look);
        // 0.32.0 (D647): the lane's A | B went; a click on the strip's row letter picks the layer, the Play view kept
        (void) panel.clickForMcp("picture.B");
        panel.frameNow();
        savePicture(*this, board.createComponentSnapshot(lane, true, 2.0f), "voices-b", look);
        (void) panel.clickForMcp("picture.A");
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
