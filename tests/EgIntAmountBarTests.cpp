// 0.18.1 (D575, the owner's "do EG int and the amount bar next"): the designer's two parts left out of 0.14.0 to 0.18.0.
// EG int on the EG card (the owner's pick "His four, Release hidden"): Attack, Decay, EG int, Sustain, EG int being the
// first filter's Env (pX.voice.env2ToP1), a second view of one setting. The amount bar on the modulation settings card
// (his cs-amount, 68 wide at 126): one of the source's modulations, set as its Matrix row; a menu with several; dim with
// none; the Matrix button opens the Matrix on it. And the owner's "watch out for overlapping text": on the EG card, the
// Amp EG card and the settings card, in their sizes, in Ice and Fresh, at the longest values each knob can show, no two
// words touch, no word meets a dial, none is cut. Groups "0.18.1: ..."; pictures panel-0181-*.png beside the test program.
// Processors and editors on the heap, each check in a member function of its own (MSVC Debug frames).

#include <cmath>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "parameters/v3/PartParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Parts.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/Sources.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Modulation.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"

namespace
{
namespace egint181
{
    namespace pv = coolsynth::parameters::v3;
    using coolsynth::controls::Knob;
    using coolsynth::ui::RoutingRow;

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

    /** A sound in a panel of the look (1 Ice, 0 Fresh), the lid open on layer A's tab. */
    std::unique_ptr<Opened> open(int look, const juce::String& sound = "Basic Arp")
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed(sound)));
        o->synth->getViewState().macrosOpen = true;
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel != nullptr)
        {
            coolsynth::panel::focus::forgetForTesting();
            auto& view = o->synth->getViewState();
            view.cardSizes.clear();
            view.pinnedCards.clear();
            view.touchedCards.clear();
            o->panel->board().setSkin(look, true);
            if (! view.lidOpen)
                (void) o->panel->clickForMcp("lid");
            (void) o->panel->clickForMcp("tab.layerA");
            o->panel->board().pointAtForTesting(nullptr);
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

    juce::Rectangle<int> areaOf(coolsynth::panel::Board& board, const juce::String& name)
    {
        if (auto* c = board.map().find(name); c != nullptr && shownOn(c, &board))
            return board.getLocalArea(c->getParentComponent(), c->getBounds());
        return {};
    }

    juce::String lineOf(PanelEditor& panel, const juce::String& name)
    {
        for (const auto& e : panel.board().map().all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return "(not in the map)";
    }

    Knob* knobAt(PanelEditor& panel, const juce::String& name) { return dynamic_cast<Knob*>(panel.board().map().find(name)); }

    float plainOf(juce::RangedAudioParameter& p) { return p.convertFrom0to1(p.getValue()); }
    void setPlain(juce::RangedAudioParameter& p, float v) { p.setValueNotifyingHost(p.convertTo0to1(v)); }

    void savePicture(juce::UnitTest& t, PanelEditor& panel, const juce::String& name, int look)
    {
        panel.frameNow();
        auto& board = panel.board();
        const auto image = board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-0181-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }

    /** The settings card's source with the most of the layer's matrix rows and effect routes, none of Env 1 and 2. */
    const coolsynth::panel::sources::Source* routedSource(coolsynth::panel::Rack& rack)
    {
        const coolsynth::panel::sources::Source* best = nullptr;
        int most = 0;
        for (const auto& s : coolsynth::panel::sources::all())
        {
            if (s.key == "env1" || s.key == "env2")
                continue;
            int n = 0;
            for (const auto& r : rack.routings().rows())
                n += r.layer == 0 && r.source == s.id && r.kind != RoutingRow::Kind::builtIn ? 1 : 0;
            if (n > most)
            {
                most = n;
                best = &s;
            }
        }
        return best;
    }

    // ---- The words drawn, as boxes (the overlap check) --------------------------------------------------------------------

    struct Word
    {
        juce::String text;
        juce::Rectangle<float> box; // the capitals' box, in the board
        bool value = false;          // a knob's value at its widest
    };
    struct Dial
    {
        juce::Point<float> centre;
        float radius = 0.0f;
    };
    struct Drawn
    {
        std::vector<Word> words;
        std::vector<Dial> dials;
        juce::StringArray cut; // a value wider than its line
    };

    /** A knob's widest value over its travel (its shown words, a short one where it has one), put back after. */
    juce::String widestValue(Knob& k)
    {
        auto* p = k.parameter();
        if (p == nullptr)
            return k.shownValue();
        const float was = p->getValue();
        juce::String widest = k.shownValue();
        float most = coolsynth::kit::shapedWidth(Knob::numberFont(), widest);
        for (int i = 0; i <= 40; ++i)
        {
            p->setValueNotifyingHost(static_cast<float>(i) / 40.0f);
            (void) k.refresh();
            const auto text = k.shownValue();
            if (const float w = coolsynth::kit::shapedWidth(Knob::numberFont(), text); w > most)
            {
                most = w;
                widest = text;
            }
        }
        p->setValueNotifyingHost(was);
        (void) k.refresh();
        return widest;
    }

    /** Every word `section` and its parts draw inside `within` (board pixels): what letter() notes ("text", the capitals'
        box), the knobs' names ("knob name", their lettered width) and each knob's widest value on its value line; the
        dials ("dial"). */
    Drawn drawnIn(coolsynth::panel::Board& board, juce::Component& section, juce::Rectangle<float> within)
    {
        Drawn out;
        std::vector<coolsynth::kit::DrawnPart> list;
        juce::Image image(juce::Image::ARGB, 1280, 1400, true, juce::SoftwareImageType());
        std::vector<Knob*> knobs;
        std::vector<Word> texts;
        std::function<void(juce::Component&)> visit = [&](juce::Component& c)
        {
            if (! c.isVisible())
                return;
            const auto at = board.getLocalPoint(&c, juce::Point<int>()).toFloat();
            list.clear();
            coolsynth::kit::listDrawnParts(&list);
            {
                juce::Graphics g(image);
                if (auto* s = dynamic_cast<coolsynth::panel::Section*>(&c))
                    s->paintStill(g);
                else
                    c.paint(g);
            }
            coolsynth::kit::listDrawnParts(nullptr);
            auto* knob = dynamic_cast<Knob*>(&c);
            if (knob != nullptr)
                knobs.push_back(knob);
            for (const auto& p : list)
            {
                const auto area = p.area + at;
                if (! within.contains(area.getCentre()))
                    continue;
                if (p.kind == "text" && knob == nullptr && p.text.trim().isNotEmpty())
                    texts.push_back({ p.text, area, false });
                else if (p.kind == "knob name" && p.text.isNotEmpty())
                {
                    const float w = coolsynth::kit::shapedWidth(Knob::nameFont(), p.text);
                    out.words.push_back({ p.text, area.withSizeKeepingCentre(w, coolsynth::panel::capHeightOf(Knob::nameFont())), false });
                }
                else if (p.kind == "dial")
                    out.dials.push_back({ area.getCentre(), area.getWidth() * 0.5f });
            }
            for (auto* child : c.getChildren())
                visit(*child);
        };
        visit(section);
        // a word lettered on a knob's value line is its value now: the widest stands for it below
        for (const auto& t : texts)
        {
            bool onValueLine = false;
            for (auto* k : knobs)
                onValueLine = onValueLine || board.getLocalArea(k, k->numberArea().toNearestInt()).toFloat().contains(t.box.getCentre());
            if (! onValueLine)
                out.words.push_back(t);
        }
        for (auto* k : knobs)
        {
            const auto line = board.getLocalArea(k, k->numberArea().toNearestInt()).toFloat();
            if (! within.contains(line.getCentre()) || k->parameter() == nullptr || ! shownOn(k, &board))
                continue;
            // 0.19.0 (D582): an upright switch of three stops, the EG card's Target: each stop's word beside the pill
            if (k->pill && k->pillOptions.size() > 2 && k->placement.has_value())
            {
                const auto words = k->pillWordsArea();
                // 0.23.0: four stops a line of 11 each, and a word with a short form drawn short, as the knob draws them
                const float lineHeight = k->pillOptions.size() >= 4 ? 11.0f : 13.0f;
                const float step = (k->placement->track.getHeight() - lineHeight) / static_cast<float>(k->pillOptions.size() - 1);
                for (int j = 0; j < k->pillOptions.size(); ++j)
                {
                    const auto drawn = k->shortValues.getValue(k->pillOptions[j], k->pillOptions[j]);
                    const float w = coolsynth::kit::shapedWidth(Knob::pillFont(), drawn);
                    const auto row = juce::Rectangle<float>(words.getX(), k->placement->track.getY() + step * static_cast<float>(j), w, lineHeight);
                    out.words.push_back({ drawn, board.getLocalArea(k, row.toNearestInt()).toFloat()
                                                                 .withSizeKeepingCentre(w, coolsynth::panel::capHeightOf(Knob::pillFont())), false });
                }
            }
            const auto text = widestValue(*k);
            const float w = coolsynth::kit::shapedWidth(Knob::numberFont(), text);
            if (w > line.getWidth() + 0.01f)
                out.cut.add(k->name + " \"" + text + "\" " + juce::String(w, 1) + " in " + juce::String(line.getWidth(), 1));
            out.words.push_back({ text, line.withSizeKeepingCentre(w, coolsynth::panel::capHeightOf(Knob::numberFont())), true });
        }
        return out;
    }

    /** What touches or overlaps, one line each: two words (1 apart at least), a word and a dial, a word past `card`. */
    juce::StringArray clashes(const Drawn& d, juce::Rectangle<float> card)
    {
        juce::StringArray out = d.cut;
        for (std::size_t i = 0; i < d.words.size(); ++i)
        {
            const auto& a = d.words[i];
            if (! card.contains(a.box))
                out.add("\"" + a.text + "\" " + a.box.toString() + " past the card " + card.toString());
            for (std::size_t j = i + 1; j < d.words.size(); ++j)
            {
                const auto& b = d.words[j];
                if (a.box.expanded(0.5f).intersects(b.box.expanded(0.5f)))
                    out.add("\"" + a.text + "\" " + a.box.toString() + " meets \"" + b.text + "\" " + b.box.toString());
            }
            for (const auto& dial : d.dials)
            {
                const auto nearest = juce::Point<float>(juce::jlimit(a.box.getX(), a.box.getRight(), dial.centre.x), juce::jlimit(a.box.getY(), a.box.getBottom(), dial.centre.y));
                if (nearest.getDistanceFrom(dial.centre) < dial.radius + 0.5f)
                    out.add("\"" + a.text + "\" " + a.box.toString() + " meets the dial at " + dial.centre.toString());
            }
        }
        return out;
    }
} // namespace egint181
} // namespace

// ---- EG int ---------------------------------------------------------------------------------------------------------------

class EgIntTests final : public juce::UnitTest
{
public:
    EgIntTests() : juce::UnitTest("0.18.1: EG int on the EG card, the first filter's Env", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        places();
        bothWays();
        idle();
    }

private:
    void places()
    {
        beginTest("EG: Attack, Decay, EG int, Target (0.19.0, D582); Sustain first behind the arrow, then Release; Amp EG as it was; both layers");
        namespace pv = egint181::pv;
        auto o = egint181::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        for (int layer = 0; layer < 2; ++layer)
        {
            (void) panel.clickForMcp(layer == 0 ? "tab.layerA" : "tab.layerB");
            panel.frameNow();
            const auto part = layer == 0 ? pv::Part::a : pv::Part::b;
            const auto base = juce::String(layer == 0 ? "card.A.EG" : "card.B.EG");
            const juce::StringArray names { "Attack", "Decay", "Env Amount", "Target" }; // 0.34.0 (D664): EG int before
            const juce::StringArray ids { pv::envelopeParameterId(part, 2, "attack"), pv::envelopeParameterId(part, 2, "decay"), pv::voiceParameterId(part, "env2ToP1"),
                                          pv::voiceParameterId(part, "env2Target") };
            for (int k = 0; k < 4; ++k)
            {
                auto* knob = egint181::knobAt(panel, base + ".knob." + juce::String(k + 1));
                expect(knob != nullptr && knob->name == names[k] && knob->parameter() != nullptr && knob->parameter()->getParameterID() == ids[k],
                       base + " knob " + juce::String(k + 1) + ": " + (knob != nullptr ? knob->name : juce::String("none")));
            }
            expect(egint181::areaOf(panel.board(), base + ".knob.5").isEmpty(), "Sustain not on the normal card");
            expect(egint181::lineOf(panel, base).contains("12 hidden"), "twelve behind the arrow: " + egint181::lineOf(panel, base));
            const auto amp = juce::String(layer == 0 ? "card.A.AMPEG" : "card.B.AMPEG");
            const juce::StringArray ampNames { "Attack", "Decay", "Sustain", "Release" };
            for (int k = 0; k < 4; ++k)
            {
                auto* knob = egint181::knobAt(panel, amp + ".knob." + juce::String(k + 1));
                expect(knob != nullptr && knob->name == ampNames[k], amp + " knob " + juce::String(k + 1) + " unchanged");
            }
            (void) panel.clickForMcp(base + ".grow");
            panel.frameNow();
            // 0.32.0 (D647): the › on EG (its row cannot widen it) opens its full view; its switches and stepped choices
            // stand in the head line, so Target is there and the knobs below are Attack, Decay, EG int, Sustain, Release
            expect(panel.board().rack().unfolded().source() != nullptr, "EG's full view open");
            expect(egint181::areaOf(panel.board(), base + ".opened.head.Target").getWidth() > 0, "full view: Target in the head line");
            // 0.33.0 (D661): the big screen: Delay, Attack, Hold, Decay, Sustain, Release, then Times, Key Time, Velocity, EG int
            auto* release = egint181::knobAt(panel, base + ".opened.knob.6");
            expect(release != nullptr && release->name == "Release", "full view: Release sixth, after Sustain (Target in the head)");
            auto* egInt = egint181::knobAt(panel, base + ".opened.knob.10");
            expect(egInt != nullptr && egInt->parameter() != nullptr && egInt->parameter()->getParameterID().endsWith("env2ToP1"), "full view: EG int last");
            panel.board().rack().closeAll();
            panel.frameNow();
        }
    }

    void bothWays()
    {
        // 0.34.0 (D664): Env Amount (EG int before) is on the Filter Env card alone; the first filter's card no longer
        // carries it as "Env"
        beginTest("Env Amount on Filter Env alone (0.34.0; EG int and the filter's Env before): set from outside, one undo step, its words");
        auto o = egint181::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto* egInt = egint181::knobAt(panel, "card.A.EG.knob.3");
        expect(egInt != nullptr && egInt->parameter() != nullptr && egInt->parameter()->getParameterID().endsWith("env2ToP1"), "Filter Env's knob 3: Env Amount");
        if (egInt == nullptr)
            return;
        for (int k = 1; k <= 4; ++k)
            if (auto* p1 = egint181::knobAt(panel, "card.A.P1.knob." + juce::String(k)); p1 != nullptr && p1->parameter() != nullptr)
                expect(! p1->parameter()->getParameterID().endsWith("env2ToP1"), "no Env on the first filter's card: knob " + juce::String(k));
        expect(panel.clickForMcp("card.A.EG.knob.3", 0.75).startsWith("Clicked"), "Env Amount set from outside");
        panel.frameNow();
        expect(egInt->valueText().contains("50"), "+50 %: " + egInt->valueText());
        expect(panel.clickForMcp("card.A.EG.knob.3", 0.25).startsWith("Clicked"), "and again");
        panel.frameNow();
        expect(o->synth->undo(), "one undo step");
        panel.frameNow();
        expect(egInt->valueText().contains("50"), "back to +50 %: " + egInt->valueText());
        const auto line = egint181::lineOf(panel, "card.A.EG.knob.3");
        expect(line.contains("how far Env 2 moves") && ! line.contains("the first filter's Env"), "what it does: " + line);
        const auto hint = panel.board().rack().describe({ { egint181::pv::voiceParameterId(egint181::pv::Part::a, "env2ToP1"), "Env Amount" }, "A · Filter Env" });
        expect(hint.contains("Env Amount") && hint.contains("how far Env 2 moves"), "its hint: " + hint);
    }

    void idle()
    {
        beginTest("EG int idle with no first filter, or with it off, saying why; awake again with it on");
        auto o = egint181::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& state = o->synth->getValueTreeState();
        auto* egInt = egint181::knobAt(panel, "card.A.EG.knob.3");
        auto* on = state.getParameter("pA.p1.on");
        auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter("pA.p1.type"));
        expect(egInt != nullptr && on != nullptr && type != nullptr);
        if (egInt == nullptr || on == nullptr || type == nullptr)
            return;
        const int typeWas = type->getIndex();
        on->setValueNotifyingHost(0.0f);
        panel.frameNow();
        expect(egInt->idle() && egInt->idleWords().contains("off"), "the filter off: " + egInt->idleWords());
        on->setValueNotifyingHost(1.0f);
        panel.frameNow();
        expect(! egInt->idleWords().contains("off"), "on again: " + egInt->idleWords());
        type->setValueNotifyingHost(type->convertTo0to1(0.0f));
        panel.frameNow();
        egInt = egint181::knobAt(panel, "card.A.EG.knob.3");
        expect(egInt != nullptr && egInt->idle() && egInt->idleWords().contains("no filter"), "no filter in the layer (0.31.0; was the first filter empty): " + (egInt != nullptr ? egInt->idleWords() : juce::String()));
        type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(typeWas)));
        panel.frameNow();
    }
};

static EgIntTests egIntTests;

// ---- The amount bar ---------------------------------------------------------------------------------------------------------

class AmountBarTests final : public juce::UnitTest
{
public:
    AmountBarTests() : juce::UnitTest("0.18.1: the amount bar on the settings card", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        places();
        followsMatrix();
        menu();
        empty();
        everySource();
        longNames();
    }

private:
    void places()
    {
        beginTest("his cs-amount: 68 wide at 126 of the card, the track 60 by 6 18 under the knobs' top; the knobs' boxes from 230");
        auto o = egint181::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& rack = board.rack();
        auto& row = rack.modulatorRow();
        const auto* source = egint181::routedSource(rack);
        expect(source != nullptr, "Basic Arp routes a source of the lane");
        if (source == nullptr)
            return;
        rack.strip().addSource(source->key);
        panel.frameNow();
        const auto plate = board.getLocalArea(&row, row.plateArea().toNearestInt()).toFloat();
        const auto track = board.getLocalArea(&row, row.amountTrackArea().toNearestInt()).toFloat();
        expect(std::abs(track.getX() - (plate.getX() + 130.0f)) < 0.51f && std::abs(track.getWidth() - 60.0f) < 0.51f, "the track: " + track.toString() + " on " + plate.toString());
        expect(std::abs(track.getY() - (plate.getY() + 28.0f)) < 0.51f && std::abs(track.getHeight() - 6.0f) < 0.51f, "18 under the knobs' top at 10");
        const auto knobs = row.knobs();
        if (! knobs.empty())
        {
            const auto box = board.getLocalArea(knobs.front()->getParentComponent(), knobs.front()->box());
            // the knob's box is 2 wider each side than its .kb of 52: its middle 26 into the .kb at 230
            expect(std::abs(box.toFloat().getCentreX() - (plate.getX() + 230.0f + 26.0f)) <= 1.0f, "the first knob's .kb at 230: " + box.toString());
        }
        expect(egint181::areaOf(board, "modrow.amount").getWidth() > 0, "named modrow.amount");
        expect(egint181::lineOf(panel, "modrow.amount").startsWith("amount bar, "), egint181::lineOf(panel, "modrow.amount"));
        const auto nameBox = board.getLocalArea(&row, row.amountNameArea().toNearestInt()).toFloat();
        const auto value = board.getLocalArea(&row, row.amountValueArea().toNearestInt()).toFloat();
        if (! knobs.empty())
        {
            const auto knobName = coolsynth::panel::Rack::nameTextArea(*knobs.front());
            expect(std::abs(nameBox.getCentreY() - board.getLocalArea(&row, knobName.toNearestInt()).toFloat().getCentreY()) <= 1.0f, "the name on the knobs' name line");
        }
        expect(value.getY() > nameBox.getBottom(), "the value under the name");
    }

    void followsMatrix()
    {
        beginTest("the bar and its Matrix row are one amount: each follows the other; drag, type, double-click, undo");
        auto o = egint181::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& rack = board.rack();
        auto& row = rack.modulatorRow();
        const auto* source = egint181::routedSource(rack);
        if (source == nullptr)
            return;
        rack.strip().addSource(source->key);
        panel.frameNow();
        expect(row.amountShown() == 0 && ! row.amountRows().empty(), "the first modulation shown");
        if (row.amountRows().empty())
            return;
        const auto shownRow = row.amountRows().front();
        auto* amount = rack.amountParameterOf(shownRow);
        expect(amount != nullptr, "its amount setting");
        if (amount == nullptr)
            return;
        egint181::setPlain(*amount, -0.35f); // as the Matrix's slider sets it
        panel.frameNow();
        expectEquals(row.amountValueText(), amount->getCurrentValueAsText(), "the bar follows its setting");
        expect(row.amountValueText().contains("35"), row.amountValueText());
        expect(panel.clickForMcp("modrow.amount", 0.75).startsWith("Clicked"), "the bar set from outside: +50 %");
        panel.frameNow();
        expectWithinAbsoluteError(egint181::plainOf(*amount), 0.5f, 0.006f, "the setting follows the bar");
        (void) panel.clickForMcp("tab.matrix");
        panel.frameNow();
        auto& matrix = board.matrix();
        int line = -1;
        for (int i = 0; i < static_cast<int>(matrix.lines().size()); ++i)
            if (matrix.lines()[static_cast<std::size_t>(i)].row.kind == shownRow.kind && matrix.lines()[static_cast<std::size_t>(i)].row.index == shownRow.index
                && matrix.lines()[static_cast<std::size_t>(i)].row.layer == shownRow.layer)
                line = i;
        expect(line >= 0 && matrix.amountText(line) == row.amountValueText(), "the Matrix row reads as the bar: " + (line >= 0 ? matrix.amountText(line) : juce::String("none")));
        expect(o->synth->undo(), "one undo step for the bar's set");
        panel.frameNow();
        expectWithinAbsoluteError(egint181::plainOf(*amount), -0.35f, 0.006f, "undone");
        (void) panel.clickForMcp("tab.layerA");
        panel.frameNow();
        expectEquals(row.amountValueText(), amount->getCurrentValueAsText(), "the bar after the undo");
        auto* bar = board.map().find("modrow.amount");
        expect(bar != nullptr && bar->getHelpText().contains("drag") && bar->getHelpText().contains("double-click: reset") && bar->getHelpText().contains("Ctrl-click: type"),
               "the Matrix row's hint: " + (bar != nullptr ? bar->getHelpText() : juce::String()));
        if (bar != nullptr) // a double-click: its default, one undo step
        {
            const auto at = bar->getLocalBounds().getCentre().toFloat();
            const auto e = juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, juce::MouseInputSource::defaultPressure,
                                            0.0f, 0.0f, 0.0f, 0.0f, bar, bar, juce::Time::getCurrentTime(), at, juce::Time::getCurrentTime(), 2, false);
            bar->mouseDoubleClick(e);
            panel.frameNow();
            expectWithinAbsoluteError(amount->getValue(), amount->getDefaultValue(), 0.004f, "double-click: its default");
        }
    }

    void menu()
    {
        beginTest("several modulations: the name is a menu choosing the one shown, a view setting; the Matrix button opens that one");
        auto o = egint181::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& rack = board.rack();
        auto& row = rack.modulatorRow();
        rack.strip().addSource("glfo2");
        panel.frameNow();
        const int source = static_cast<int>(coolsynth::synth::v3::ModSource::glfo2);
        for (const auto* id : { "pA.g1.p4", "pA.p1.p1" })
            if (row.amountRows().size() < 2)
                (void) rack.routings().add(0, source, id, 0.2f);
        panel.frameNow();
        expect(row.amountRows().size() >= 2, "two modulations from Layer LFO 2: " + juce::String(static_cast<int>(row.amountRows().size())));
        if (row.amountRows().size() < 2)
            return;
        const auto stateBefore = o->synth->getValueTreeState().copyState().toXmlString();
        expect(panel.clickForMcp("modrow.amount.name").startsWith("Clicked") && board.menu().showing(), "the name opens its menu");
        expect(board.menu().spec().mapName == "modrow.amount.menu", board.menu().spec().mapName);
        const auto rows = board.menu().rows();
        expect(static_cast<int>(rows.size()) == static_cast<int>(row.amountRows().size()) && rows.front().ticked, "a row each, the one shown ticked");
        if (rows.size() >= 2)
        {
            const auto answer = panel.clickForMcp("modrow.amount.menu." + rows[1].text);
            expect(answer.startsWith("Clicked"), answer);
            panel.frameNow();
            expectEquals(row.amountShown(), 1, "the second shown");
            expect(o->synth->getViewState().amountBarShows.size() == 1, "kept with the view");
            expectEquals(o->synth->getValueTreeState().copyState().toXmlString(), stateBefore, "nothing of the sound changed");
            expect(row.says().contains("(2 of "), row.says());
            expect(panel.clickForMcp("modrow.matrix").startsWith("Clicked"), "the Matrix button");
            panel.frameNow();
            const int at = board.matrix().selection();
            const auto& wanted = row.amountRows()[1];
            expect(at >= 0 && board.matrix().lines()[static_cast<std::size_t>(at)].row.kind == wanted.kind && board.matrix().lines()[static_cast<std::size_t>(at)].row.index == wanted.index,
                   "the Matrix opens on the modulation the bar shows (TODO 68)");
        }
        else
            board.menu().close();
    }

    void empty()
    {
        beginTest("a modulator with none: no bar (0.22.0), \"Not used.\" and how to make one in its place");
        auto o = egint181::open(1, "Supersaw");
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& rack = panel.board().rack();
        auto& row = rack.modulatorRow();
        rack.strip().addSource("chaos");
        panel.frameNow();
        expect(row.source() != nullptr && row.source()->key == "chaos", "Chaos on the card");
        expect(row.amountRows().empty(), "Supersaw routes no Chaos");
        // 0.22.0 (D591): no bar at all with none, the "not used" words in its place
        expect(row.amountTrackArea().isEmpty(), "no bar");
        expect(row.amountValueText().isEmpty(), "no value");
        auto* bar = panel.board().map().find("modrow.amount");
        expect(bar == nullptr || ! egint181::shownOn(bar, &panel.board()), "the bar not shown: " + egint181::lineOf(panel, "modrow.amount"));
        expect(panel.board().map().find("modrow.amount.name") == nullptr || ! egint181::shownOn(panel.board().map().find("modrow.amount.name"), &panel.board()),
               "no menu with none");
        expect(row.says().contains("no bar: \"Not used. Drag onto a knob.\""), row.says());
    }

    void everySource()
    {
        beginTest("every modulator's card holds the bar with all its knobs inside the card");
        auto o = egint181::open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& rack = board.rack();
        auto& row = rack.modulatorRow();
        for (const auto& s : coolsynth::panel::sources::all())
        {
            if (s.key == "env1" || s.key == "env2")
                continue;
            rack.strip().addSource(s.key);
            panel.frameNow();
            if (row.source() == nullptr || row.source()->key != s.key)
            {
                expect(false, "the card shows " + s.key);
                continue;
            }
            const auto plate = row.plateArea();
            const auto track = row.amountTrackArea();
            // 0.22.0 (D591): the bar only with a Matrix connection or an effect route (this sound has none for most), never on
            // Pitch bend's card; the knobs after the bar's column all the same
            const bool barExpected = ! row.amountRows().empty() && s.key != "bend";
            expect(barExpected ? (! track.isEmpty() && plate.contains(track)) : track.isEmpty(), s.key + ": the bar on its card only with a connection");
            expect(plate.getWidth() <= coolsynth::panel::ModulatorRow::plateWidth, s.key + ": within the lane, " + juce::String(plate.getWidth()));
            for (auto* k : row.knobs())
            {
                const auto kb = row.getLocalArea(k->getParentComponent(), k->box()).toFloat();
                expect(plate.contains(kb) && kb.getX() > track.getRight() + 30.0f, s.key + ": " + k->name + " after the bar, on the card");
            }
        }
    }

    void longNames()
    {
        beginTest("a long target's name is fitted to the bar's 80: smaller down to 8, then the setting alone; never cut");
        using coolsynth::panel::ModulatorRow;
        for (const auto& [target, setting] : { std::pair<juce::String, juce::String> { "VA 2 Detune", "Detune" }, { "Wavetable 2 Position", "Position" },
                                               { "Wavetable 3 Sample Pick Position", "Pick Position" }, { "Master Reverb 2 Shimmer", "Shimmer" } })
            for (bool menuShown : { false, true })
            {
                const auto [words, font] = ModulatorRow::fitAmountName(target, setting, menuShown);
                const float room = ModulatorRow::amountWidth + 2.0f * ModulatorRow::amountWordsOver - (menuShown ? 8.0f : 0.0f);
                expect(coolsynth::kit::shapedWidth(font, words) <= room + 0.01f, target + ": " + words + " fits " + juce::String(room));
                expect(words == target ? font.getHeight() >= egint181::Knob::nameFont().getHeight() * 8.0f / egint181::Knob::nameSize - 0.01f : words == setting, target + " lettered " + words);
            }
    }
};

static AmountBarTests amountBarTests;

// ---- No two words touch ---------------------------------------------------------------------------------------------------

class NoOverlapTests final : public juce::UnitTest
{
public:
    NoOverlapTests() : juce::UnitTest("0.18.1: no two words touch on the EG, Amp EG and settings cards", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
        {
            envelopeCards(look);
            settingsCard(look);
        }
    }

private:
    void report(const juce::String& what, const juce::StringArray& found)
    {
        logMessage(what + ": " + (found.isEmpty() ? juce::String("no overlap") : found.joinIntoString("; ")));
        expect(found.isEmpty(), what + ": " + found.joinIntoString("; "));
    }

    void envelopeCards(int look)
    {
        const auto lookName = juce::String(look == 1 ? "Ice" : "Fresh");
        beginTest(lookName + ": Amp EG and EG, normal and unfolded (they never fold), at every knob's widest value");
        auto o = egint181::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& rack = board.rack();
        for (int layer = 0; layer < 2; ++layer)
        {
            (void) panel.clickForMcp(layer == 0 ? "tab.layerA" : "tab.layerB");
            panel.frameNow();
            const auto letter = juce::String(layer == 0 ? "A" : "B");
            for (const juce::String code : { "AMPEG", "EG" })
            {
                const auto cardName = "card." + letter + "." + code;
                const auto card = egint181::areaOf(board, cardName).toFloat();
                report(lookName + " " + cardName + " normal", egint181::clashes(egint181::drawnIn(board, board, card), card));
                (void) panel.clickForMcp(cardName + ".grow");
                panel.frameNow();
                const auto opened = board.getLocalArea(&rack.unfolded(), rack.unfolded().getLocalBounds()).toFloat();
                const auto plate = opened.withTrimmedBottom(12.0f); // its component 12 more, for the shadow
                report(lookName + " " + cardName + " unfolded", egint181::clashes(egint181::drawnIn(board, rack.unfolded(), plate), plate));
                rack.closeAll();
                panel.frameNow();
            }
        }
    }

    void settingsCard(int look)
    {
        const auto lookName = juce::String(look == 1 ? "Ice" : "Fresh");
        beginTest(lookName + ": the settings card of every modulator, with each of its modulations on the bar at -100 %; folded");
        auto o = egint181::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& rack = board.rack();
        auto& row = rack.modulatorRow();
        // long targets for Layer LFO 1: the bar shows each in turn
        const int glfo1 = static_cast<int>(coolsynth::synth::v3::ModSource::glfo1);
        for (const auto* id : { "pA.g1.p4", "pA.p1.p1", "pA.mix.level", "pA.i1.p1", "pA.g2.fine" })
            (void) rack.routings().add(0, glfo1, id, -1.0f);
        for (const auto& s : coolsynth::panel::sources::all())
        {
            if (s.key == "env1" || s.key == "env2")
                continue;
            rack.strip().addSource(s.key);
            panel.frameNow();
            if (row.source() == nullptr || row.source()->key != s.key)
                continue;
            const int shows = juce::jmax(1, static_cast<int>(row.amountRows().size()));
            for (int i = 0; i < shows; ++i)
            {
                if (! row.amountRows().empty())
                {
                    row.showAmountOf(i);
                    if (auto* p = rack.amountParameterOf(row.amountRows()[static_cast<std::size_t>(i)]))
                        egint181::setPlain(*p, -1.0f);
                    panel.frameNow();
                }
                const auto plate = board.getLocalArea(&row, row.plateArea().toNearestInt()).toFloat();
                report(lookName + " " + s.key + (row.amountRows().empty() ? juce::String(" (none)") : " bar " + row.amountNameLettered()),
                       egint181::clashes(egint181::drawnIn(board, row, plate), plate));
            }
        }
        (void) panel.clickForMcp("modrow.fold");
        panel.frameNow();
        const auto line = board.getLocalArea(&row, row.getLocalBounds()).toFloat();
        report(lookName + " the settings card folded", egint181::clashes(egint181::drawnIn(board, row, line), line));
        (void) panel.clickForMcp("modrow.fold");
    }
};

static NoOverlapTests noOverlapTests;

// ---- Pictures ---------------------------------------------------------------------------------------------------------------

class EgIntSnapshotTests final : public juce::UnitTest
{
public:
    EgIntSnapshotTests() : juce::UnitTest("PanelSnapshot (0.18.1): EG int and the amount bar", "CoolSynth") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        for (int look = 1; look >= 0; --look)
            pictures(look);
    }

private:
    void pictures(int look)
    {
        beginTest("panel-0181-open, -eg-unfolded, -bar-one, -bar-several, -bar-none, -closed, -matrix-list");
        auto o = egint181::open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& rack = panel.board().rack();
        const auto* source = egint181::routedSource(rack);
        if (source != nullptr)
            rack.strip().addSource(source->key);
        egint181::savePicture(*this, panel, "open", look);
        egint181::savePicture(*this, panel, "bar-one", look);
        (void) panel.clickForMcp("card.A.EG.grow");
        egint181::savePicture(*this, panel, "eg-unfolded", look);
        rack.closeAll();
        rack.strip().addSource("glfo2");
        panel.frameNow();
        const int glfo2 = static_cast<int>(coolsynth::synth::v3::ModSource::glfo2);
        (void) rack.routings().add(0, glfo2, "pA.g1.p4", 0.25f);
        (void) rack.routings().add(0, glfo2, "pA.p1.p1", -1.0f);
        panel.frameNow();
        egint181::savePicture(*this, panel, "bar-several", look);
        rack.strip().addSource("chaos");
        egint181::savePicture(*this, panel, "bar-none", look);
        (void) panel.clickForMcp("tab.matrix");
        (void) panel.clickForMcp("matrix.list");
        egint181::savePicture(*this, panel, "matrix-list", look);
        (void) panel.clickForMcp("tab.layerA");
        // 0.25.0 (D604): the closed lid is the Editor hidden with the Play lanes shown (the Arp, Chord and Voices lanes)
        (void) panel.clickForMcp("lid");
        if (! o->synth->getViewState().playOpen)
            panel.board().togglePlay();
        egint181::savePicture(*this, panel, "closed", look);
        { // the sound list's search (0.25.0: a popup from the sound's name): "Search sounds" whole in the field
            if (! panel.board().soundListOpen())
                panel.board().openBrowser();
            panel.frameNow();
            auto& field = panel.board().soundList().searchField();
            const float words = coolsynth::kit::shapedWidth(field.getFont(), field.getTextToShowWhenEmpty());
            const float room = static_cast<float>(field.getWidth() - field.getLeftIndent() - field.getBorder().getLeftAndRight());
            expect(words <= room, "\"Search sounds\" whole: " + juce::String(words, 1) + " in " + juce::String(room, 1));
            (void) panel.board().closeSoundList();
            panel.frameNow();
        }
        // 0.18.4: the Arp's and the Chord's strips grey while off, in their colour while on
        const auto idleStrips = [&panel]
        {
            panel.frameNow();
            std::vector<coolsynth::kit::DrawnPart> list;
            juce::Image image(juce::Image::ARGB, 1280, 1400, true, juce::SoftwareImageType());
            coolsynth::kit::listDrawnParts(&list);
            {
                juce::Graphics g(image);
                panel.board().arpBox().paintStill(g);
            }
            coolsynth::kit::listDrawnParts(nullptr);
            juce::StringArray grey;
            for (const auto& d : list)
                if (d.kind == "label idle")
                    grey.add(d.text);
            return grey;
        };
        const auto chordOn = [&panel] { return egint181::lineOf(panel, "chord.on").startsWith("switch, Chord on"); };
        if (! chordOn())
            (void) panel.clickForMcp("chord.on");
        egint181::savePicture(*this, panel, "closed-0184-both-on", look);
        expect(chordOn(), "the Chord on");
        expect(idleStrips().isEmpty(), "no grey strip with the Arp and the Chord on: " + idleStrips().joinIntoString(", "));
        (void) panel.clickForMcp("arp.on");
        (void) panel.clickForMcp("chord.on");
        egint181::savePicture(*this, panel, "closed-0184-both-off", look);
        expect(! chordOn(), "the Chord off");
        expect(idleStrips().size() == 2, "the Arp's and the Chord's strips grey while off: " + idleStrips().joinIntoString(", "));
    }
};

static EgIntSnapshotTests egIntSnapshotTests;
