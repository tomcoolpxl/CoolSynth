// 0.11.2 (WP37), four small rules from the layout draft: the panel's short names "Oct" and "Res" (the DAW's, the hint
// line's and the Matrix's names kept), "FX send" on the third fader, the Modulation lane in the draft's blue and the
// envelope lanes in its purple (words on a pale plate darkened in their hue), the lane's name strip joined to its lane,
// 22 wide, grey while nothing in the lane is on. Read through the knobs, the kit's drawn parts, pixels of the board and
// the MCP's names, on Supersaw with WP29's typical layer A. Groups "WP37: ..." and the pictures "PanelSnapshot (0.11.2,
// WP37): ..." (panel-rules-*.png beside the test program, Ice first, then -fresh). Processors and editors on the heap,
// each check in a member function of its own (MSVC Debug frames).

#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ViewState.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Skin.h"

namespace
{
namespace smallRules
{
    using coolsynth::controls::Knob;
    using coolsynth::panel::Board;
    using Kind = coolsynth::ui::InterfaceModel::KnobKind;
    namespace kit = coolsynth::kit;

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

    /** WP29's typical sound on layer A: two VAs, a Ladder, LoFi and Reverb. */
    void typical(SynthAudioProcessor& synth)
    {
        const juce::StringArray sources { "VA", "VA", "" }, shapers { "Ladder", "", "" }, inserts { "LoFi", "Reverb", "", "", "", "" };
        for (int i = 0; i < 3; ++i)
        {
            put(synth, 0, 0, i, sources[i]);
            put(synth, 0, 1, i, shapers[i]);
        }
        for (int i = 0; i < 6; ++i)
            put(synth, 0, 3, i, inserts[i]);
    }

    /** Supersaw with the typical layer A, the lid open on layer A's tab, the Pinned strip shown; no panel: null. */
    std::unique_ptr<Opened> open(int look)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            o->panel->board().setSkin(look, true);
            typical(*o->synth);
            if (! o->synth->getViewState().lidOpen)
                (void) o->panel->clickForMcp("lid");
            (void) o->panel->clickForMcp("tab.layerA");
            if (! o->synth->getViewState().macrosShown())
                (void) o->panel->clickForMcp("pinned");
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

    /** Every knob shown on the board (cards, the opened card, the modulator row, the Pinned strip). */
    std::vector<Knob*> knobsShown(Board& board)
    {
        std::vector<Knob*> out;
        std::function<void(juce::Component&)> visit = [&](juce::Component& c)
        {
            if (! c.isVisible())
                return;
            if (auto* k = dynamic_cast<Knob*>(&c))
                out.push_back(k);
            for (auto* child : c.getChildren())
                visit(*child);
        };
        visit(board);
        return out;
    }

    Knob* knobOf(Board& board, const juce::String& parameterId)
    {
        for (auto* k : knobsShown(board))
            if (k->parameter() != nullptr && k->parameter()->getParameterID() == parameterId)
                return k;
        return nullptr;
    }

    /** The first card knob shown by its whole name. */
    Knob* knobNamed(Board& board, const juce::String& name)
    {
        for (auto* k : knobsShown(board))
            if (k->name == name && k->parameter() != nullptr)
                return k;
        return nullptr;
    }

    /** What the whole board draws (each visible component, its still pictures included), in the board's pixels. */
    std::vector<kit::DrawnPart> drawnOnBoard(Board& board)
    {
        std::vector<kit::DrawnPart> out;
        std::vector<kit::DrawnPart> list;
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

    int distance(juce::Colour a, juce::Colour b)
    {
        return juce::jmax(std::abs(a.getRed() - b.getRed()), std::abs(a.getGreen() - b.getGreen()), std::abs(a.getBlue() - b.getBlue()));
    }

    juce::Rectangle<int> areaOf(Board& board, const juce::String& name)
    {
        if (auto* c = board.map().find(name))
            return board.getLocalArea(c->getParentComponent(), c->getBounds());
        return {};
    }

    juce::Image snapshot(PanelEditor& panel)
    {
        panel.frameNow();
        auto& board = panel.board();
        return board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
    }

    juce::String lineOf(const juce::String& screen, const juce::String& name)
    {
        return screen.fromFirstOccurrenceOf("  " + name + ": ", false, false).upToFirstOccurrenceOf("\n", false, false);
    }

    /** panel-rules-NAME.png (Ice) or panel-rules-NAME-fresh.png beside the test program. */
    void savePicture(juce::UnitTest& t, const juce::Image& image, const juce::String& name, int look)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-rules-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }

    /** The last knob of the eight that holds no macro (0-based for pinToKnob), or -1. */
    int lastFreePlace(coolsynth::ui::InterfaceModel& model)
    {
        for (int n = 8; n >= 1; --n)
            if (model.knobKind(n) != Kind::macro)
                return n - 1;
        return -1;
    }
} // namespace smallRules
} // namespace

// ---- Oct and Res ---------------------------------------------------------------------------------------------------

class SmallRulesNamesTests final : public juce::UnitTest
{
public:
    SmallRulesNamesTests() : juce::UnitTest("WP37: Oct and Res on the panel, the DAW's, the hint line's and the Matrix's names kept", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        table();
        panelNames();
        hostNames();
    }

private:
    void table()
    {
        namespace mk = coolsynth::panel::mainKnobs;
        beginTest("The panel's short names: Octave as Oct, Resonance as Res on every type; nothing else new");
        expectEquals(mk::panelShortName("Octave"), juce::String("Oct"));
        expectEquals(mk::panelShortName("Resonance"), juce::String("Res"));
        expect(mk::panelShortName("Octaves").isEmpty(), "the Arp's Octaves keeps its word");
        expect(mk::panelShortName("Cutoff").isEmpty() && mk::panelShortName("Res").isEmpty());
        expectEquals(mk::shortNameOf(mk::Kind::filter, "Diode", "Resonance"), juce::String("Res"));
        expectEquals(mk::shortNameOf(mk::Kind::source, "Noise", "Resonance"), juce::String("Res"));
        expectEquals(mk::shortNameOf(mk::Kind::filter, "SVF", "Resonance"), juce::String("Res"));
        expectEquals(mk::shortNameOf(mk::Kind::source, "Wavetable", "Octave"), juce::String("Oct"));
        expectEquals(mk::shortNameOf(mk::Kind::source, "String", "Pick Position"), juce::String("Pick Pos"), "the table's own first");
        // the Matrix's words: the whole name
        expectEquals(mk::panelName(mk::Kind::filter, "Ladder", "Resonance"), juce::String("Resonance"));
    }

    void panelNames()
    {
        using namespace smallRules;
        auto o = open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& model = o->synth->getInterfaceModel();

        beginTest("The Ladder card letters Res under Resonance; its hint, box words and read_screen keep the whole name");
        auto* res = knobNamed(board, "Resonance");
        expect(res != nullptr, "the Ladder's Resonance shown");
        const juce::String resId = res != nullptr && res->parameter() != nullptr ? res->parameter()->getParameterID() : juce::String();
        if (res != nullptr)
        {
            expectEquals(res->lettered, juce::String("Res"));
            const auto parts = drawnOnBoard(board);
            expect(drawn(parts, "knob name", "Res").has_value(), "\"Res\" drawn under the knob");
            expect(! drawn(parts, "knob name", "Resonance").has_value(), "\"Resonance\" not drawn under a knob");
            expect(res->hint().contains("Resonance"), "the hint line's words: " + res->hint());
            const auto screen = panel.describeForMcp(true);
            expect(screen.contains("knob, Resonance (printed Res) = "), "read_screen: " + screen.fromFirstOccurrenceOf("knob, Reso", true, false).upToFirstOccurrenceOf("\n", false, false));
        }

        beginTest("The opened VA card letters Oct under Octave; read_screen says it");
        // 0.32.0 (D647): the › widens the card first and opens its full view once the row has no room
        for (int i = 0; i < 6 && board.rack().unfolded().source() == nullptr; ++i)
        {
            (void) panel.clickForMcp("card.A.G1.grow");
            panel.frameNow();
        }
        Knob* oct = nullptr;
        for (auto* k : board.rack().unfolded().knobs())
            if (k != nullptr && k->isVisible() && k->parameter() != nullptr && k->name == "Octave")
                oct = k;
        expect(oct != nullptr, "the opened card shows Octave");
        if (oct != nullptr)
        {
            expectEquals(oct->name, juce::String("Octave"));
            expectEquals(oct->lettered, juce::String("Oct"));
            expect(drawn(drawnOnBoard(board), "knob name", "Oct").has_value(), "\"Oct\" drawn under it");
            expect(oct->hint().contains("Octave"), oct->hint());
            expect(panel.describeForMcp(true).contains("knob, Octave (printed Oct) = "), "read_screen says Oct");
        }
        (void) panel.clickForMcp("escape");
        panel.frameNow();

        beginTest("A pin of Resonance letters Res in the Pinned strip; read_screen says it; the host's name stays whole");
        const int place = lastFreePlace(model);
        expect(place >= 0 && resId.isNotEmpty(), "a free place and the Resonance");
        if (place >= 0 && resId.isNotEmpty())
        {
            o->synth->pinToKnob(resId, place);
            panel.frameNow();
            const auto name = "macro." + juce::String(place + 1);
            auto* k = dynamic_cast<Knob*>(board.map().find(name));
            expect(k != nullptr, name);
            if (k != nullptr)
            {
                expectEquals(k->name, juce::String("Resonance"));
                expectEquals(k->lettered, juce::String("Res"));
            }
            const auto parts = drawnOnBoard(board);
            expect(drawn(parts, "text", "Res").has_value(), "\"Res\" lettered in the strip");
            const auto line = lineOf(panel.describeForMcp(true), name);
            expect(line.startsWith("knob, Resonance (printed Res) = "), "read_screen: " + line);
            auto* hostKnob = o->synth->getParameters()[place];
            expectEquals(hostKnob->getName(64), juce::String(place + 1) + " Resonance", "the DAW's lane of the knob keeps the whole name");
        }
    }

    void hostNames()
    {
        beginTest("The DAW's names of Octave and Resonance as in 0.11.1, the place in the panel's words since 0.30.0");
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(juce::jmax(0, smallRules::soundNamed("Supersaw")));
        smallRules::typical(*synth);
        auto& state = synth->getValueTreeState();
        // a slot's setting by its name, in the slot's parameters pX.sN.p1 to p24
        const auto settingOf = [&](const juce::String& slot, const juce::String& setting)
        {
            for (int n = 1; n <= 24; ++n)
                if (auto* p = state.getParameter(slot + ".p" + juce::String(n)); p != nullptr && coolsynth::parameters::v3::settingNameOf(*p) == setting)
                    return p->getParameterID();
            return juce::String();
        };
        // 0.11.1's names for these parameters (HostNamesTests' rule: the place first, the setting's whole word); Octave a
        // source slot's fixed parameter, pX.gN.oct
        for (const auto& [id, name] : { std::pair<juce::String, juce::String> { "pA.g1.oct", "A Source 1 Octave" }, { "pA.g2.oct", "A Source 2 Octave" }, { "pB.g3.oct", "B Source 3 Octave" } })
        {
            auto* p = state.getParameter(id);
            expect(p != nullptr, id + " exists");
            if (p != nullptr)
                expectEquals(p->getName(128), name, id);
        }
        const auto ladderRes = settingOf("pA.p1", "Resonance");
        expect(ladderRes.isNotEmpty(), "the Ladder's Resonance");
        if (auto* p = state.getParameter(ladderRes))
        {
            expectEquals(p->getName(128), juce::String("A Filter 1 Resonance"));
            expectEquals(p->getName(8), juce::String("Resonanc"), "VST3's short title: the setting alone, cut to 8");
        }
        if (auto* fx = state.getParameter("volumeFx"))
            expectEquals(fx->getName(128), juce::String("FX Send"), "the third fader's DAW name, the panel's word (0.30.0)");
    }
};

// ---- The lane colours ------------------------------------------------------------------------------------------------

class SmallRulesColoursTests final : public juce::UnitTest
{
public:
    SmallRulesColoursTests() : juce::UnitTest("WP37: the lane colours per look, their contrast pairs, FX send", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        palettes();
        onTheBoard(1);
        onTheBoard(0);
    }

private:
    static float hueOf(juce::Colour c) { return c.getHue() * 360.0f; }

    void palettes()
    {
        namespace kit = coolsynth::kit;
        beginTest("Ice: the draft's blue and purple as drawn; the grey and the words on the plate darkened in their hues");
        const auto ice = kit::ice();
        expect(ice.laneModulationHue == juce::Colour(0xffffcc00), "the Mods lane #ffcc00 (0.29.0, D633; was #7fd4ff)");
        expect(ice.laneEnvelopeHue == juce::Colour(0xff9d8cff), "the envelope lanes #9d8cff");
        const juce::Colour iceLane(0xffc0ccd3);
        expect(ice.strip == iceLane && ice.laneSources == iceLane, "the lane's ground #c0ccd3");
        const float draftGrey = kit::contrastRatio(juce::Colour(0xff9fb0ba), iceLane);
        const float grey = kit::contrastRatio(ice.laneIdle, iceLane), greyWords = kit::contrastRatio(ice.laneIdleInk, ice.laneIdle);
        const float blueWords = kit::contrastRatio(ice.labelInk, ice.laneModulationHue), purpleWords = kit::contrastRatio(ice.labelInk, ice.laneEnvelopeHue);
        const float lfoText = kit::contrastRatio(ice.lfoOnPlate, ice.plate), envText = kit::contrastRatio(ice.envelopeOnPlate, ice.plate);
        logMessage("Ice: the draft's grey " + juce::String(draftGrey, 2) + " on the lane; " + ice.laneIdle.toDisplayString(false) + " " + juce::String(grey, 2)
                   + ", its words " + juce::String(greyWords, 2) + "; the strips' words on blue " + juce::String(blueWords, 2) + ", on purple " + juce::String(purpleWords, 2)
                   + "; LFO words " + ice.lfoOnPlate.toDisplayString(false) + " " + juce::String(lfoText, 2) + " and envelope words "
                   + ice.envelopeOnPlate.toDisplayString(false) + " " + juce::String(envText, 2) + " on the card (as drawn "
                   + juce::String(kit::contrastRatio(ice.lfo, ice.plate), 2) + " and " + juce::String(kit::contrastRatio(ice.envelope, ice.plate), 2) + ")");
        expect(draftGrey < 1.5f, "the draft's grey is weak on the lane");
        // 0.13.0 (D560): the outside designer's idle grey is the draft's #9fb0ba (weak on the lane, as above): his choice,
        // listed in TODO 66; its words read
        expect(grey >= 3.0f || ice.laneIdle == juce::Colour(0xff9fb0ba), "the grey strip 3:1 against the lane, or the designer's grey");
        expect(greyWords >= 4.5f, "the grey strip's words 4.5:1");
        expect(blueWords >= 4.5f && purpleWords >= 4.5f, "the strips' words 4.5:1");
        expect(lfoText >= 4.5f && envText >= 4.5f, "LFO and envelope words on the card 4.5:1");
        expect(kit::contrastRatio(ice.lfo, ice.plate) < 3.0f, "the yellow as drawn does not read as words on the card");
        expectWithinAbsoluteError(hueOf(ice.laneIdle), hueOf(juce::Colour(0xff9fb0ba)), 3.0f, "the grey in the draft's grey's hue");
        expectWithinAbsoluteError(hueOf(ice.lfoOnPlate), hueOf(ice.laneModulationHue), 3.0f, "the dark yellow in the yellow's hue");
        expectWithinAbsoluteError(hueOf(ice.envelopeOnPlate), hueOf(ice.laneEnvelopeHue), 3.0f, "the dark purple in the purple's hue");

        beginTest("Fresh: the same hues reading on its lanes; the grey words 4.5:1 on every lane");
        const auto fresh = kit::fresh();
        expectWithinAbsoluteError(hueOf(fresh.laneModulationHue), hueOf(juce::Colour(0xffffcc00)), 3.0f, "Fresh's Mods yellow in the designer's hue");
        expectWithinAbsoluteError(hueOf(fresh.laneEnvelopeHue), hueOf(juce::Colour(0xff9d8cff)), 3.0f, "Fresh's envelope purple in the draft's hue");
        expectWithinAbsoluteError(hueOf(fresh.laneIdle), hueOf(juce::Colour(0xff9fb0ba)), 3.0f, "Fresh's grey in the draft's grey's hue");
        juce::StringArray said;
        for (const auto& [name, ground] : { std::pair { "Sources", fresh.laneSources }, std::pair { "Filters", fresh.laneFilters }, std::pair { "Effects", fresh.laneEffects },
                                            std::pair { "Amp", fresh.laneAmp }, std::pair { "Modulation", fresh.laneModulation } })
        {
            const float g = kit::contrastRatio(fresh.laneIdle, ground), b = kit::contrastRatio(fresh.laneModulationHue, ground), pu = kit::contrastRatio(fresh.laneEnvelopeHue, ground);
            said.add(juce::String(name) + " grey " + juce::String(g, 2) + ", blue " + juce::String(b, 2) + ", purple " + juce::String(pu, 2));
            expect(g >= 4.5f && b >= 4.5f && pu >= 4.5f, juce::String(name) + ": the strips' words 4.5:1 on Fresh's lane");
        }
        logMessage("Fresh on its lanes: " + said.joinIntoString("; "));
        expect(fresh.lfoOnPlate == fresh.lfo && fresh.envelopeOnPlate == fresh.envelope, "Fresh's words on its card in the sources' own colours");
    }

    void onTheBoard(int look)
    {
        using namespace smallRules;
        const juce::String which = look == 1 ? "Ice: " : "Fresh: ";
        auto o = open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        const auto& p = board.skin().colours;

        beginTest(which + "the Modulation strip blue, Amp env and Filter env purple; the modulator's knobs in the source's colour");
        const auto image = snapshot(panel);
        const auto filters = areaOf(board, "rack.A.filters");
        const int modTop = filters.getBottom() + 8;
        const int envTop = areaOf(board, "rack.A.sources").getY();
        if (p.labelTabs)
        {
            // 0.25.0 (D604): the strips 22 wide at the lanes' left edges, the left lane's at the content's left (20, was
            // 16) and the right lane's at 902 (1260 - 358, was 906); read 3 into the left strip and 19 into the right one
            // (3 before its right edge), as before
            namespace tl = coolsynth::panel::topLayout;
            const int modX = static_cast<int>(tl::left) + 3, envX = static_cast<int>(tl::right - 358.0f) + 19; // 23 and 921
            expect(distance(image.getPixelAt(modX, modTop + 12), p.laneModulationHue) <= 2, which + "the Modulation strip: " + image.getPixelAt(modX, modTop + 12).toDisplayString(false));
            expect(distance(image.getPixelAt(envX, envTop + 12), p.laneEnvelopeHue) <= 2, which + "the Amp env strip: " + image.getPixelAt(envX, envTop + 12).toDisplayString(false));
            expect(distance(image.getPixelAt(envX, filters.getY() + 12), p.laneEnvelopeHue) <= 2, which + "the Filter env strip: " + image.getPixelAt(envX, filters.getY() + 12).toDisplayString(false));
        }
        for (auto* k : board.rack().modulatorRow().knobs())
            if (k != nullptr && k->isVisible() && board.rack().modulatorRow().source() != nullptr)
            {
                const auto family = board.rack().modulatorRow().source()->family;
                namespace src = coolsynth::panel::sources;
                const auto want = family == src::Family::envelope ? p.envelope : family == src::Family::lfo ? p.lfo : p.ink;
                expect(k->band == want, which + "the modulator's knob " + k->name + " in its source's colour");
            }

        beginTest(which + "the third fader is FX send on the panel, read_screen and the controller line; its DAW name unchanged");
        auto* fader = dynamic_cast<Knob*>(board.map().find("fader.effects"));
        expect(fader != nullptr && fader->name == "FX send", which + "fader.effects named FX send");
        expect(lineOf(panel.describeForMcp(true), "fader.effects").startsWith("knob, fader, FX send = "), lineOf(panel.describeForMcp(true), "fader.effects"));
        // 0.25.0 (D604): the faders carry no names; the designer's cap is lettered "Fx" (the name FX send in the hint,
        // read_screen and the controller line)
        expect(drawn(drawnOnBoard(board), "thumb", "Fx").has_value(), which + "its cap lettered \"Fx\"");
        expect(! drawn(drawnOnBoard(board), "text", "Effects").has_value(), which + "no \"Effects\" lettered");
    }
};

// ---- The strip joined, 22 wide, grey with nothing on -----------------------------------------------------------------

class SmallRulesStripTests final : public juce::UnitTest
{
public:
    SmallRulesStripTests() : juce::UnitTest("WP37: the lane's name strip joined to its lane, 22 wide, grey with nothing on; the alignment", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            joined(look);
            grey(look);
        }
    }

private:
    void joined(int look)
    {
        using namespace smallRules;
        const juce::String which = look == 1 ? "Ice: " : "Fresh: ";
        auto o = open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        const auto& p = board.skin().colours;
        beginTest(which + "each strip at its lane's left edge, 22 wide, the lane's height; no ground between strip and lane");
        const auto image = snapshot(panel);
        const auto parts = drawnOnBoard(board);
        const auto laneAt = [&](juce::Rectangle<float> strip)
        {
            for (const auto& part : parts)
                if (part.kind == "lane" && std::abs(part.area.getX() - strip.getX()) < 0.01f && std::abs(part.area.getY() - strip.getY()) < 0.01f)
                    return std::optional<juce::Rectangle<float>>(part.area);
            return std::optional<juce::Rectangle<float>>();
        };
        // 0.25.0 (D604): the modulation lane's strip is the designer's "Layer A modulation"
        for (const auto* label : { "Sources", "Filters", "Amp env", "Envelope", "Mods", "Fx" } /* 0.29.0: the designer's tags */)
        {
            const auto strip = drawn(parts, "label", label);
            expect(strip.has_value(), which + label + " drawn");
            if (! strip.has_value())
                continue;
            expectWithinAbsoluteError(strip->getWidth(), 22.0f, 0.01f, which + label + ": 22 wide");
            const auto lane = laneAt(*strip);
            expect(lane.has_value(), which + label + ": a lane drawn from the strip's top left");
            if (lane.has_value())
                expectWithinAbsoluteError(strip->getHeight(), lane->getHeight(), 0.01f, which + label + ": the lane's height");
            // along a line 12 under the lane's top, from the strip into the lane: the strip's colour, then at once the lane's
            const int y = juce::roundToInt(strip->getY()) + 12, right = juce::roundToInt(strip->getRight());
            for (int x = right; x < right + 2; ++x)
                expect(distance(image.getPixelAt(x, y), p.panel) > 4, which + label + ": no ground at x " + juce::String(x) + ": " + image.getPixelAt(x, y).toDisplayString(false));
            const auto laneColour = image.getPixelAt(right, y), stripColour = image.getPixelAt(right - 1, y);
            expect(distance(laneColour, p.panel) > 4, which + label + ": the lane's tint right after the strip, not the ground: " + laneColour.toDisplayString(false));
            if (p.labelTabs)
                expect(distance(stripColour, laneColour) > 4,
                       which + label + ": the strip's fill up to its right edge: " + stripColour.toDisplayString(false));
            // left of the strip: the board's ground
            // 0.13.0 (D560): or the designer's tag shadow on it, darker than the ground
            const auto left = image.getPixelAt(juce::roundToInt(strip->getX()) - 1, y);
            expect(distance(left, p.panel) <= 4 || ! p.light || (p.tagShadow > 0.0f && left.getPerceivedBrightness() < p.panel.getPerceivedBrightness()),
                   which + label + ": the ground left of the lane (or the tag's shadow on it): " + left.toDisplayString(false));
        }

        // 0.14.0 (WP40, D566): the designer's lanes, 109 high, the cards 6 after the strips; the right lane at 906.
        // 0.25.0 (D604): on his content from 20: the strips at 20 and 902, the cards at 48 and 930
        beginTest(which + "the alignment: the cards 6 after the strips; the right lane where WP40 puts it");
        const auto sourcesStrip = areaOf(board, "rack.A.sources");
        expect(sourcesStrip.getX() == 20 && sourcesStrip.getWidth() == 22 && sourcesStrip.getHeight() == 113, which + "the Sources strip 20 to 42, 113 high (0.33.0): " + sourcesStrip.toString());
        expectEquals(areaOf(board, "card.A.G1").getX(), 48, which + "the first source card at 48");
        expectEquals(areaOf(board, "card.A.P1").getX(), 48, which + "the first filter card at 48");
        expectEquals(areaOf(board, "card.A.I1").getX(), 48, which + "the first effect card at 48");
        expectEquals(areaOf(board, "card.A.AMPEG").getX(), 930, which + "Amp EG at 930, 6 after the strip at 902 to 924");
        expect(areaOf(board, "source.add").getX() >= 40, which + "the chips from 40");
        auto& modRow = board.rack().modulatorRow();
        expectEquals(board.getLocalArea(modRow.getParentComponent(), modRow.getBounds()).getX(), 42, which + "the modulator row from the strip's right, 42");
        if (const auto amp = drawn(parts, "label", "Amp env"))
            expectWithinAbsoluteError(amp->getX(), 902.0f, 0.01f, which + "the Amp env strip at the right lane's 902");
        if (const auto chip = drawn(drawnOnBoard(board), "chip", "LFO 1"))
            expect(chip->getX() >= 40.0f, which + "the first chip from 40");
    }

    void grey(int look)
    {
        using namespace smallRules;
        const juce::String which = look == 1 ? "Ice: " : "Fresh: ";
        auto o = open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& synth = *o->synth;
        const auto& p = board.skin().colours;
        const auto idle = [&](const juce::String& label)
        {
            panel.frameNow();
            return drawn(drawnOnBoard(board), "label idle", label).has_value();
        };
        const auto stripPixel = [&](const juce::String& part)
        {
            const auto image = snapshot(panel);
            const auto a = areaOf(board, part);
            return image.getPixelAt(a.getX() + 3, a.getY() + 12);
        };

        beginTest(which + "a strip in its lane's colour while something in the lane is on; grey with nothing on or nothing in it");
        expect(! idle("Sources") && ! idle("Filters") && ! idle("Fx"), which + "all on: no grey strip");
        if (p.labelTabs)
            expect(distance(stripPixel("rack.A.sources"), p.source) <= 2, which + "Sources in its colour");
        expect(lineOf(panel.describeForMcp(true), "rack.A.sources").contains("in the lane's colour"), lineOf(panel.describeForMcp(true), "rack.A.sources"));
        // the sources switched off: grey, back on: its colour
        (void) panel.clickForMcp("card.A.G1.lamp");
        expect(! idle("Sources"), which + "one source still on: not grey");
        (void) panel.clickForMcp("card.A.G2.lamp");
        expect(idle("Sources"), which + "both sources off: grey");
        if (p.labelTabs)
            expect(distance(stripPixel("rack.A.sources"), p.laneIdle) <= 2, which + "the grey fill: " + stripPixel("rack.A.sources").toDisplayString(false));
        expect(lineOf(panel.describeForMcp(true), "rack.A.sources").contains("strip grey"), lineOf(panel.describeForMcp(true), "rack.A.sources"));
        (void) panel.clickForMcp("card.A.G2.lamp");
        expect(! idle("Sources"), which + "one back on: its colour again");
        // the filters lane empty
        put(synth, 0, 1, 0, "");
        expect(idle("Filters"), which + "the Filters lane empty: grey");
        put(synth, 0, 1, 0, "Ladder");
        expect(! idle("Filters"), which + "a Ladder in it: its colour");
        // the layer's effects off
        (void) panel.clickForMcp("card.A.I1.lamp");
        (void) panel.clickForMcp("card.A.I2.lamp");
        expect(idle("Fx"), which + "the layer's effects off: grey");
        // the master effects: off, their own strip grey; the layer's not touched by them
        juce::StringArray masters;
        for (const auto& e : board.map().all())
            if (e.name.startsWith("card.M.") && e.name.endsWith(".lamp") && shownOn(e.component, &board))
                masters.add(e.name);
        logMessage(which + "master lamps: " + masters.joinIntoString(", "));
        expect(! masters.isEmpty(), which + "Supersaw has master effects");
        expect(! idle("Master fx"), which + "a master effect on: the Master effects strip in its colour");
        for (const auto& m : masters)
            (void) panel.clickForMcp(m);
        expect(idle("Master fx"), which + "the master effects off: grey");
        // the envelope lanes and the Modulation lane are never grey (the draft: Amp EG and EG always play)
        expect(! idle("Amp env") && ! idle("Filter env") && ! idle("Mods"), which + "the envelope and Modulation strips keep their colours");
    }
};

// ---- The pictures --------------------------------------------------------------------------------------------------

class SmallRulesPictureTests final : public juce::UnitTest
{
public:
    SmallRulesPictureTests() : juce::UnitTest("PanelSnapshot (0.11.2, WP37): the small rules' pictures", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("panel-rules-*.png, Ice then Fresh");
        for (int look = 1; look >= 0; --look)
            pictures(look);
    }

private:
    static juce::Image crop(coolsynth::panel::Board& board, juce::Rectangle<int> area, float zoom)
    {
        return board.createComponentSnapshot(area.getIntersection(board.getLocalBounds()), true, zoom);
    }

    void pictures(int look)
    {
        using namespace smallRules;
        auto o = open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& model = o->synth->getInterfaceModel();
        // a pin of the Ladder's Resonance, so the Pinned strip shows Res
        if (auto* res = knobNamed(board, "Resonance"); res != nullptr && res->parameter() != nullptr)
            if (const int place = lastFreePlace(model); place >= 0)
                o->synth->pinToKnob(res->parameter()->getParameterID(), place);
        (void) panel.clickForMcp("source.lfo1");
        panel.frameNow();
        logMessage("the modulator shown: " + juce::String(board.rack().modulatorRow().source() != nullptr ? board.rack().modulatorRow().source()->name : juce::String("none")));
        savePicture(*this, snapshot(panel), "open", look);

        // the lanes' left edges at 2x: the Filters switched off, its strip grey beside the coloured ones
        (void) panel.clickForMcp("card.A.P1.lamp");
        panel.frameNow();
        const auto top = areaOf(board, "rack.A.sources").getY() - 6, bottom = areaOf(board, "rack.A.effects").getBottom() + 6;
        savePicture(*this, crop(board, { 0, top, 140, bottom - top }, 2.0f), "lanes", look);
        (void) panel.clickForMcp("card.A.P1.lamp");
        panel.frameNow();

        // a card with Oct (the opened VA 1) over the Ladder card with Res, each at 2x
        const auto ladder = crop(board, areaOf(board, "card.A.P1").expanded(6), 2.0f);
        (void) panel.clickForMcp("card.A.G1.grow");
        panel.frameNow();
        const auto unfolded = crop(board, board.getLocalArea(board.rack().unfolded().getParentComponent(), board.rack().unfolded().getBounds()).expanded(6), 2.0f);
        (void) panel.clickForMcp("escape");
        panel.frameNow();
        juce::Image both(juce::Image::ARGB, juce::jmax(unfolded.getWidth(), ladder.getWidth()), unfolded.getHeight() + 16 + ladder.getHeight(), true, juce::SoftwareImageType());
        {
            juce::Graphics g(both);
            g.fillAll(board.skin().colours.panel);
            g.drawImageAt(unfolded, 0, 0);
            g.drawImageAt(ladder, 0, unfolded.getHeight() + 16);
        }
        savePicture(*this, both, "names", look);
    }
};

static SmallRulesNamesTests smallRulesNamesTests;
static SmallRulesColoursTests smallRulesColoursTests;
static SmallRulesStripTests smallRulesStripTests;
static SmallRulesPictureTests smallRulesPictureTests;
