// 0.11.1 (WP36), the one-ring look: the knob at the layout draft's size with its kept cap pictures, one ring per knob
// (the rest dot, the live dot, spans on demand, the dashed empty track), the pin number on the cap, the controller's
// square, the screens' rounded glass, the on/off dot first in the head and the selected card's outline inside its
// plate; the cards' knobs 54 apart. Read through the knobs' own state, the kit's drawn parts (kit::listDrawnParts),
// pixels and the MCP's names, on Supersaw with WP29's typical layers. Groups "WP36: ..." and the pictures
// "PanelSnapshot (0.11.1, WP36): ..." (panel-look-*.png beside the test program, Ice first, then -fresh). The processors
// and editors live on the heap, each check in a member function of its own (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "interface/ModRoutings.h"
#include "interface/ViewState.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "synth/v3/Part.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Draw.h"
#include "ui/kit/Fonts.h"
#include "ui/kit/Skin.h"

namespace
{
namespace oneRing
{
    using coolsynth::controls::Knob;
    using coolsynth::panel::Board;
    using Kind = coolsynth::ui::InterfaceModel::KnobKind;
    namespace kit = coolsynth::kit;

    const juce::Colour ink(0xff1f2a31);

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

    /** 0.32.0 (D647): the rack's rows laid out as a sound loads them (Rack's loadLayout): the held sizes and the order
        of touching cleared, as a load clears them. Slot types set after a load keep the old sound's sizes otherwise. */
    void asLoaded(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        synth.getViewState().cardSizes.clear();
        synth.getViewState().touchedCards.clear();
        // the rows placed again now (a frame alone keeps a row as placed while nothing in it changed), so each lays its
        // cards out afresh, with no size held
        for (int row = 0; row < 3; ++row)
            panel.board().rack().row(row).lookAgain();
        panel.frameNow();
        panel.frameNow();
    }

    /** The words the map gives `part`, empty when it has none. */
    juce::String lineOf(const coolsynth::panel::UiMap& map, const juce::String& part)
    {
        for (const auto& e : map.all())
            if (e.name == part)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }

    /** 0.32.0 (D647): `card`'s full view, reached as a player does: a folded card opened first, then its › (.grow)
        clicked until the row cannot widen it and it opens the full view ("card.X.Y.opened"). True when it shows. */
    bool openFull(PanelEditor& panel, const juce::String& card)
    {
        auto& board = panel.board();
        const auto shown = [&]
        {
            auto* c = board.map().find(card + ".opened");
            for (auto* at = c; at != nullptr && at != &board; at = at->getParentComponent())
                if (! at->isVisible())
                    return false;
            return c != nullptr && ! c->getBounds().isEmpty();
        };
        if (lineOf(board.map(), card).contains("(folded"))
        {
            (void) panel.clickForMcp(card + ".open");
            panel.frameNow();
        }
        for (int i = 0; i < 8 && ! shown(); ++i)
        {
            if (lineOf(board.map(), card + ".grow").contains("dimmed"))
                break;
            (void) panel.clickForMcp(card + ".grow");
            panel.frameNow();
        }
        return shown();
    }

    /** Supersaw with the typical layer A, the lid open on layer A's tab, the Pinned strip shown; no panel: null.
        0.25.0 (D604): "lid" is an alias of view.editor and "pinned" of view.controls; both shown at first, clicked only
        when hidden. 0.32.0 (D647): the rows then laid out as if the typical layer had loaded (asLoaded): the two VAs
        at five knobs each (2 x 371 and the combine block fill the Sources' 748), not Supersaw's held sizes. */
    std::unique_ptr<Opened> open(int look = 1)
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
            asLoaded(*o->synth, *o->panel);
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

    Knob* knobNamed(Board& board, const juce::String& name) { return dynamic_cast<Knob*>(board.map().find(name)); }

    /** Every card knob in view by its name (card.*.knob.N), in the map's order. */
    std::vector<std::pair<juce::String, Knob*>> cardKnobs(Board& board)
    {
        std::vector<std::pair<juce::String, Knob*>> out;
        for (const auto& e : board.map().all())
            if (e.name.startsWith("card.") && e.name.fromLastOccurrenceOf(".", false, false).containsOnly("0123456789")
                && e.name.upToLastOccurrenceOf(".", false, false).endsWith(".knob"))
                if (auto* k = dynamic_cast<Knob*>(e.component); k != nullptr && shownOn(k, &board))
                    out.emplace_back(e.name, k);
        return out;
    }

    juce::Point<float> centreOf(Board& board, Knob& k) { return board.getLocalPoint(&k, k.centre()); }

    int distance(juce::Colour a, juce::Colour b)
    {
        return juce::jmax(std::abs(a.getRed() - b.getRed()), std::abs(a.getGreen() - b.getGreen()), std::abs(a.getBlue() - b.getBlue()));
    }

    int countOf(const juce::String& text, const juce::String& what)
    {
        int n = 0;
        for (int at = text.indexOf(what); at >= 0; at = text.indexOf(at + what.length(), what))
            ++n;
        return n;
    }

    juce::Image snapshot(PanelEditor& panel, bool frame = true)
    {
        if (frame)
            panel.frameNow();
        auto& board = panel.board();
        return board.createComponentSnapshot(board.getLocalBounds(), true, 1.0f);
    }

    /** What `c` draws by itself, in its own pixels (its children apart). */
    std::vector<kit::DrawnPart> drawnBy(juce::Component& c)
    {
        std::vector<kit::DrawnPart> list;
        juce::Image image(juce::Image::ARGB, juce::jmax(1, c.getWidth()), juce::jmax(1, c.getHeight()), true, juce::SoftwareImageType());
        kit::listDrawnParts(&list);
        {
            juce::Graphics g(image);
            c.paint(g);
        }
        kit::listDrawnParts(nullptr);
        return list;
    }

    std::vector<kit::DrawnPart> ofKind(const std::vector<kit::DrawnPart>& parts, const juce::String& kind)
    {
        std::vector<kit::DrawnPart> out;
        for (const auto& p : parts)
            if (p.kind == kind)
                out.push_back(p);
        return out;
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

    int firstMacro(coolsynth::ui::InterfaceModel& model)
    {
        for (int k = 1; k <= 8; ++k)
            if (model.knobKind(k) == Kind::macro)
                return k;
        return 0;
    }

    int macroSourceOf(int knob) { return static_cast<int>(coolsynth::synth::v3::macroSource(knob - 1)); }
    int sourceOf(coolsynth::synth::v3::ModSource s) { return static_cast<int>(s); }

    /** The routing rows of layer A that move `id` from `source`. */
    std::vector<coolsynth::ui::RoutingRow> rowsOf(coolsynth::ui::ModRoutings& routings, const juce::String& id, int source = -1)
    {
        std::vector<coolsynth::ui::RoutingRow> out;
        for (const auto& r : routings.rows())
            if (r.layer == 0 && r.targetId == id && (source < 0 || r.source == source))
                out.push_back(r);
        return out;
    }

    /** panel-look-NAME.png (Ice) or panel-look-NAME-fresh.png beside the test program. */
    void savePicture(juce::UnitTest& t, const juce::Image& image, const juce::String& name, int look)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        const auto file = folder.getChildFile("panel-look-" + name + (look == 0 ? juce::String("-fresh") : juce::String()) + ".png");
        file.deleteFile();
        juce::FileOutputStream out(file);
        juce::PNGImageFormat().writeImageToStream(image, out);
        t.expect(image.isValid(), name);
    }
} // namespace oneRing
} // namespace

// ---- The kit: the knob's figures and its kept pictures ---------------------------------------------------------------

class OneRingKitTests final : public juce::UnitTest
{
public:
    OneRingKitTests() : juce::UnitTest("WP36: the knob's figures and its kept cap pictures", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("The layout draft's knob: ring 38.7 on a 44 knob, cap 27.9, arc 5.4, pointer 2.4, the dots and the pin circle");
        figures();
        beginTest("The cap is made once per diameter, look and scale; a paint after that makes none (no blur in a paint)");
        kept();
        beginTest("The live dot sits on the ring's middle at the value in use; the rest dot under the ring at 6 o'clock");
        dots();
        beginTest("A span over the value arc is a 1.8 line in the track's colour; on the empty track its colour, full width");
        spanLine();
        beginTest("WP36 repair: a span on the empty track inset, the ring's edges the track's colour along it, both looks");
        spanInset();
        beginTest("WP36 repair: at 100 % the cut runs through the value arc; a span shown there stays whole");
        cutAtFull();
        beginTest("WP36 repair: a pinned knob's pointer reaches the cap's edge less 2, past its number's circle");
        pinnedPointer();
        beginTest("WP36 repair: the cut's cost on 23 knobs at the screen's 1.75, against the same knobs uncut");
        cutCost();
    }

private:
    void figures()
    {
        using namespace oneRing;
        const auto geo = kit::knobGeometry({ 44.0f, 0.5f, juce::Colours::red, false, 0.0f, 0.0f });
        logMessage("ring " + juce::String(geo.outer * 2.0f, 2) + ", cap " + juce::String(geo.cap * 2.0f, 2) + ", arc " + juce::String(geo.width, 2)
                   + ", pointer " + juce::String(geo.pointerWidth, 2) + ", rest dot " + juce::String(geo.dot * 2.0f, 2) + ", live dot "
                   + juce::String(geo.liveDot * 2.0f, 2) + ", pin " + juce::String(geo.pin * 2.0f, 2));
        expectWithinAbsoluteError(geo.outer * 2.0f, 38.72f, 0.05f, "ring");
        expectWithinAbsoluteError(geo.cap * 2.0f, 27.85f, 0.1f, "cap");
        expectWithinAbsoluteError(geo.width, 5.43f, 0.05f, "arc touching the cap");
        expectWithinAbsoluteError(geo.cap + geo.width, geo.outer, 0.01f, "no gap between the cap and the arc");
        expectWithinAbsoluteError(geo.pointerWidth, 2.42f, 0.05f, "pointer");
        expectWithinAbsoluteError(geo.dot * 2.0f, 4.0f, 0.1f, "rest dot");
        expectWithinAbsoluteError(geo.liveDot * 2.0f, 4.4f, 0.1f, "live dot");
        expectWithinAbsoluteError(geo.pin * 2.0f, 15.73f, 0.1f, "pin circle");
        const auto small = kit::knobGeometry({ 18.0f, 0.5f, juce::Colours::red, false, 0.0f, 0.0f });
        expectWithinAbsoluteError(small.outer * 2.0f, 16.2f, 0.05f, "the narrow effect card's small knob");
        const auto strip = kit::knobGeometry({ 44.0f, 0.5f, juce::Colours::red, true, 0.0f, 48.0f });
        expectWithinAbsoluteError(strip.outer * 2.0f, 48.0f, 0.01f, "the Pinned strip's larger knob");
        expectWithinAbsoluteError(strip.cap / strip.outer, geo.cap / geo.outer, 0.001f, "the same proportions");
    }

    void kept()
    {
        using namespace oneRing;
        for (int look = 1; look >= 0; --look)
        {
            kit::Skin skin;
            skin.colours = look == 1 ? kit::ice() : kit::fresh();
            const kit::KnobLook knob { 44.0f, 0.6f, skin.colours.valueBand, false, 0.0f, 37.37f }; // a diameter no other test draws
            juce::Image image(juce::Image::ARGB, 128, 128, true, juce::SoftwareImageType());
            const int before = kit::knobPicturesMade();
            {
                juce::Graphics g(image);
                kit::drawKnobStill(g, skin, { 64.0f, 64.0f }, knob);
                kit::drawKnobMoving(g, skin, { 64.0f, 64.0f }, knob);
            }
            const int first = kit::knobPicturesMade() - before;
            {
                juce::Graphics g(image);
                for (int i = 0; i < 3; ++i)
                {
                    kit::drawKnobStill(g, skin, { 64.0f, 64.0f }, knob);
                    kit::drawKnobMoving(g, skin, { 64.0f, 64.0f }, knob);
                }
            }
            const int again = kit::knobPicturesMade() - before - first;
            juce::Image twice(juce::Image::ARGB, 256, 256, true, juce::SoftwareImageType());
            {
                juce::Graphics g(twice);
                g.addTransform(juce::AffineTransform::scale(2.0f));
                kit::drawKnobStill(g, skin, { 64.0f, 64.0f }, knob);
                kit::drawKnobMoving(g, skin, { 64.0f, 64.0f }, knob);
            }
            const int scaled = kit::knobPicturesMade() - before - first - again;
            const juce::String name = look == 1 ? "Ice" : "Fresh";
            logMessage(name + ": first paint " + juce::String(first) + " pictures, three more paints " + juce::String(again) + ", at 200 % " + juce::String(scaled));
            expectEquals(first, 2, name + ": the cap and its shadow, once");
            expectEquals(again, 0, name + ": none again");
            expectEquals(scaled, 2, name + ": its own pair at another scale");
        }
    }

    void dots()
    {
        using namespace oneRing;
        kit::Skin skin;
        skin.colours = kit::ice();
        const kit::KnobLook knob { 44.0f, 0.3f, skin.colours.valueBand, false, 0.0f, 0.0f };
        const auto geo = kit::knobGeometry(knob);
        const juce::Point<float> c { 64.0f, 64.0f };
        kit::KnobMarks marks;
        marks.live = 0.7f;
        marks.restDot = juce::Colours::orange;
        marks.restRim = true;
        juce::Image image(juce::Image::ARGB, 128, 128, true, juce::SoftwareImageType());
        std::vector<kit::DrawnPart> list;
        kit::listDrawnParts(&list);
        {
            juce::Graphics g(image);
            kit::drawKnobMoving(g, skin, c, knob, marks);
        }
        kit::listDrawnParts(nullptr);
        const auto live = ofKind(list, "live dot");
        const auto rest = ofKind(list, "rest dot");
        expectEquals(static_cast<int>(live.size()), 1, "one live dot");
        expectEquals(static_cast<int>(rest.size()), 1, "one rest dot");
        if (live.size() == 1)
        {
            const float a = juce::degreesToRadians(-135.0f + 270.0f * 0.7f);
            const juce::Point<float> want { c.x + geo.middle * std::sin(a), c.y - geo.middle * std::cos(a) };
            expect(live.front().area.getCentre().getDistanceFrom(want) < 0.01f, "on the middle line at the value in use");
        }
        if (rest.size() == 1)
            expect(rest.front().area.getCentre().getDistanceFrom({ c.x, c.y + geo.middle }) < 0.01f, "at 6 o'clock on the middle line");
        // its rim in ink on Ice: the pixel at the dot's middle orange, its edge dark
        const auto middle = image.getPixelAt(static_cast<int>(std::floor(c.x)), static_cast<int>(std::floor(c.y + geo.middle)));
        expect(distance(middle, juce::Colours::orange) < 40, "the dot's colour: " + middle.toDisplayString(false));
    }

    void spanLine()
    {
        using namespace oneRing;
        for (int look = 1; look >= 0; --look)
        {
            kit::Skin skin;
            skin.colours = look == 1 ? kit::ice() : kit::fresh();
            const float scale = 4.0f;
            const kit::KnobLook knob { 44.0f, 0.75f, skin.colours.valueBand, false, 0.0f, 0.0f };
            const auto geo = kit::knobGeometry(knob);
            const juce::Point<float> c { 32.0f, 32.0f };
            kit::KnobMarks marks;
            marks.spans.push_back({ juce::Colours::magenta, 0.75f, 0.25f, 9, true }); // from 0.25 to 0.75: over the arc to 0.75 all along
            marks.spans.push_back({ juce::Colours::magenta, 0.75f, 0.95f, 9, true }); // and on the empty track to 0.95
            juce::Image image(juce::Image::ARGB, 256, 256, true, juce::SoftwareImageType());
            {
                juce::Graphics g(image);
                g.addTransform(juce::AffineTransform::scale(scale));
                kit::drawKnobMoving(g, skin, c, knob, marks);
            }
            const auto at = [&](float r, float n)
            {
                const float a = juce::degreesToRadians(-135.0f + 270.0f * n);
                return image.getPixelAt(juce::roundToInt((c.x + r * std::sin(a)) * scale), juce::roundToInt((c.y - r * std::cos(a)) * scale));
            };
            const juce::String name = look == 1 ? "Ice" : "Fresh";
            expect(distance(at(geo.middle, 0.5f), skin.colours.track) < 24, name + ": the middle line in the track's colour over the arc: " + at(geo.middle, 0.5f).toDisplayString(false));
            expect(distance(at(geo.middle + 1.8f, 0.5f), skin.colours.valueBand) < 24, name + ": the arc beside it: " + at(geo.middle + 1.8f, 0.5f).toDisplayString(false));
            // WP36 repair: inset on the empty track, 1 px of track each side (was: full width, sampled at middle + 1.8)
            expect(distance(at(geo.middle + 1.2f, 0.85f), juce::Colours::magenta) < 24, name + ": the span's colour on the empty track");
            expect(distance(at(geo.middle, 0.85f), juce::Colours::magenta) < 24, name + ": on its middle too");
        }
    }

    // ---- WP36 repair ------------------------------------------------------------------------------------------------

    static juce::Image drawn(const coolsynth::kit::Skin& skin, const coolsynth::kit::KnobLook& knob, const coolsynth::kit::KnobMarks& marks, float scale)
    {
        juce::Image image(juce::Image::ARGB, juce::roundToInt(64.0f * scale), juce::roundToInt(64.0f * scale), true, juce::SoftwareImageType());
        {
            juce::Graphics g(image);
            g.addTransform(juce::AffineTransform::scale(scale));
            coolsynth::kit::drawKnobMoving(g, skin, { 32.0f, 32.0f }, knob, marks);
        }
        return image;
    }

    static juce::Colour pixelOn(const juce::Image& image, float scale, float r, float n)
    {
        const float a = juce::degreesToRadians(-135.0f + 270.0f * n);
        return image.getPixelAt(juce::roundToInt((32.0f + r * std::sin(a)) * scale), juce::roundToInt((32.0f - r * std::cos(a)) * scale));
    }

    void spanInset()
    {
        using namespace oneRing;
        for (int look = 1; look >= 0; --look)
        {
            kit::Skin skin;
            skin.colours = look == 1 ? kit::ice() : kit::fresh();
            const juce::String name = look == 1 ? "Ice" : "Fresh";
            const float scale = 4.0f;
            const kit::KnobLook knob { 44.0f, 0.25f, skin.colours.valueBand, false, 0.0f, 0.0f };
            const auto geo = kit::knobGeometry(knob);
            // a selected or armed source's span (its colour) and a hovered knob's reach (pale), each on the empty track
            const juce::Colour colours[] { juce::Colours::magenta, juce::Colour(0xffeef3f6) };
            for (const auto colour : colours)
            {
                kit::KnobMarks marks;
                marks.ground = skin.colours.plate;
                marks.spans.push_back({ colour, 0.4f, 0.9f, 9, true });
                const auto image = drawn(skin, knob, marks, scale);
                for (const float n : { 0.45f, 0.65f, 0.85f })
                {
                    const auto outerEdge = pixelOn(image, scale, geo.outer - 0.5f, n), innerEdge = pixelOn(image, scale, geo.cap + 0.5f, n);
                    const auto middle = pixelOn(image, scale, geo.middle, n);
                    const juce::String at = name + " " + colour.toDisplayString(false) + " at " + juce::String(n, 2);
                    expect(distance(outerEdge, skin.colours.track) < 24, at + ": the ring's outer edge the track's: " + outerEdge.toDisplayString(false));
                    expect(distance(innerEdge, skin.colours.track) < 24, at + ": its inner edge the track's: " + innerEdge.toDisplayString(false));
                    expect(distance(middle, colour) < 24, at + ": the span between: " + middle.toDisplayString(false));
                }
            }
        }
    }

    void cutAtFull()
    {
        using namespace oneRing;
        for (int look = 1; look >= 0; --look)
        {
            kit::Skin skin;
            skin.colours = look == 1 ? kit::ice() : kit::fresh();
            const juce::String name = look == 1 ? "Ice" : "Fresh";
            const float scale = 4.0f;
            const kit::KnobLook knob { 44.0f, 1.0f, skin.colours.valueBand, false, 0.0f, 0.0f };
            const auto geo = kit::knobGeometry(knob);
            const auto ground = skin.colours.plate;
            // the plate's colour along the value arc's middle, between n from and to
            const auto gapsIn = [&](const juce::Image& image, float from, float to)
            {
                int count = 0;
                for (float n = from; n <= to; n += 0.0025f)
                    count += distance(pixelOn(image, scale, geo.middle, n), ground) < 24 ? 1 : 0;
                return count;
            };
            kit::KnobMarks marks;
            marks.ground = ground;
            const int plain = gapsIn(drawn(skin, knob, marks, scale), 0.01f, 0.99f);
            marks.dashed = true;
            std::vector<kit::DrawnPart> parts;
            kit::listDrawnParts(&parts);
            const int cut = gapsIn(drawn(skin, knob, marks, scale), 0.01f, 0.99f);
            kit::listDrawnParts(nullptr);
            logMessage(name + " at 100 %: " + juce::String(plain) + " samples in the plate's colour plain, " + juce::String(cut) + " cut");
            expectEquals(plain, 0, name + ": a full arc without the cut");
            expect(cut > 60, name + ": gaps through the value arc at 100 %");
            const auto notes = ofKind(parts, "dashed track");
            expect(notes.size() == 1 && notes[0].text.getIntValue() > 0, name + ": noted with its gaps through the arc");
            // a span the held source already has there stays whole
            marks.spans.push_back({ juce::Colours::magenta, 0.3f, 0.6f, 9, true });
            const auto image = drawn(skin, knob, marks, scale);
            expectEquals(gapsIn(image, 0.305f, 0.595f), 0, name + ": no gap along the span");
            expect(gapsIn(image, 0.62f, 0.99f) > 20, name + ": gaps past it");
        }
    }

    void pinnedPointer()
    {
        using namespace oneRing;
        kit::Skin skin;
        skin.colours = kit::ice();
        const kit::KnobLook knob { 44.0f, 0.62f, skin.colours.valueBand, false, 0.0f, 0.0f };
        const auto geo = kit::knobGeometry(knob);
        const auto tipOf = [&](int pin)
        {
            kit::KnobMarks marks;
            marks.ground = skin.colours.plate;
            marks.pin = pin;
            std::vector<kit::DrawnPart> parts;
            kit::listDrawnParts(&parts);
            (void) drawn(skin, knob, marks, 2.0f);
            kit::listDrawnParts(nullptr);
            const auto pointers = ofKind(parts, "pointer");
            return pointers.size() == 1 ? pointers[0].text.getFloatValue() : 0.0f;
        };
        const float plain = tipOf(0), pinned = tipOf(5);
        logMessage("the pointer's tip at " + juce::String(plain, 2) + " plain, " + juce::String(pinned, 2) + " pinned; the circle's radius "
                   + juce::String(geo.pin, 2) + ": " + juce::String(plain - geo.pin, 2) + " beside it before, " + juce::String(pinned - geo.pin, 2) + " now");
        expectWithinAbsoluteError(plain, geo.pointerTo + geo.pointerWidth * 0.5f, 0.02f, "unpinned: as the draft");
        expectWithinAbsoluteError(pinned, geo.cap - 2.0f, 0.02f, "pinned: to the cap's edge less 2");
        expect(pinned - geo.pin >= 3.0f, "pinned: at least 3 px beside the number's circle");
    }

    void cutCost()
    {
        using namespace oneRing;
        kit::Skin skin;
        skin.colours = kit::ice();
        // 23 knobs (the armed board's count), values spread, each with the armed source's span on every fourth
        juce::Image image(juce::Image::ARGB, 1400, 140, true, juce::SoftwareImageType());
        const auto paint = [&](bool dashed)
        {
            juce::Graphics g(image);
            g.addTransform(juce::AffineTransform::scale(1.75f));
            for (int i = 0; i < 23; ++i)
            {
                const kit::KnobLook knob { 44.0f, static_cast<float>(i) / 22.0f, skin.colours.valueBand, false, 0.0f, 0.0f };
                kit::KnobMarks marks;
                marks.ground = skin.colours.plate;
                marks.dashed = dashed;
                if (i % 4 == 0)
                    marks.spans.push_back({ juce::Colours::magenta, 0.2f, 0.5f, 9, true });
                kit::drawKnobMoving(g, skin, { 30.0f + 34.0f * static_cast<float>(i % 23), 40.0f }, knob, marks);
            }
        };
        const auto median = [&](bool dashed)
        {
            std::vector<double> times;
            for (int run = 0; run < 15; ++run)
            {
                const double start = juce::Time::getMillisecondCounterHiRes();
                paint(dashed);
                times.push_back(juce::Time::getMillisecondCounterHiRes() - start);
            }
            std::sort(times.begin(), times.end());
            return times[times.size() / 2];
        };
        (void) median(false);
        const double plain = median(false), cut = median(true);
        logMessage("23 knobs' moving parts: " + juce::String(plain, 2) + " ms uncut, " + juce::String(cut, 2) + " ms cut, "
                   + juce::String(cut - plain, 2) + " ms for the cut (medians of 15)");
        expect(cut > 0.0, "timed");
    }
};

// ---- The panel: one ring on every knob -------------------------------------------------------------------------------

class OneRingPanelTests final : public juce::UnitTest
{
public:
    OneRingPanelTests() : juce::UnitTest("WP36: one ring on every knob, the rest dot, spans, the dashed track", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A knob modulated by 3 sources, pinned, on the card in hand, armed: nothing drawn round its ring but the controller's square");
        noSecondRing();
        beginTest("The rest dot: none unmodulated, the colour for one, ink for several (Fresh pale), none when bypassed");
        restDot();
        beginTest("The live dot: none without a note; at the value in use with one");
        liveDot();
        beginTest("A selected macro's span on exactly the knobs it moves; a hovered knob's reach of all its modulations");
        spans();
        beginTest("The dashed empty track on exactly the knobs that can take the armed macro, in pick mode, under a drag; never two at once");
        dashed();
        beginTest("A drag on a span sets the amount in one undo step (the MCP's .span); let go at 0 it removes the modulation");
        dragSpan();
        beginTest("A click on the rest dot opens the knob's box (the MCP's .mod); read_screen says the sources and amounts");
        restDotClick();
        beginTest("The pin number on the cap, lit but not inverted (0.29.0) while the pointer is on its knob; the controller's square clear of it and of the ring");
        pins();
        beginTest("The on/off dot first in the head, left of the arrow and the name; its click switches the slot");
        headDot();
        beginTest("The screens' curve inside the rounded glass; the selected card's outline inside its plate");
        screensAndOutline();
        beginTest("The cards' knobs 54 apart on one line, both looks; the Arp lane's too; a warm whole-board paint makes no picture");
        spacing();
        beginTest("The cap's shadow drawn again over the value arc: its cost on the whole board's paint, Ice");
        shadowCost();
        beginTest("WP36 repair: an armed macro on knobs at 100 %: gaps through the arc on one that can take it, none on one that cannot");
        armedAtFull();
        beginTest("WP36 repair: the opened card's controller numbers are the card's outlined squares at each knob's top right");
        openedNumbers();
        beginTest("WP36 repair: pick mode's and the armed state's words leave the hint line when they end, the pointer on nothing");
        standingWordsGo();
    }

    /** The plate's colour along the value arc's middle of a card knob, painted alone at 4x. */
    int gapsOnArc(coolsynth::controls::Knob& k, juce::Colour ground)
    {
        using namespace oneRing;
        const float scale = 4.0f;
        juce::Image image(juce::Image::ARGB, juce::jmax(1, k.getWidth()) * 4, juce::jmax(1, k.getHeight()) * 4, true, juce::SoftwareImageType());
        {
            juce::Graphics g(image);
            g.addTransform(juce::AffineTransform::scale(scale));
            static_cast<juce::Component&>(k).paint(g);
        }
        const auto geo = kit::knobGeometry(k.look());
        const auto c = k.centre();
        int count = 0;
        for (float n = 0.01f; n <= 0.99f; n += 0.0025f)
        {
            const float a = juce::degreesToRadians(-135.0f + 270.0f * n);
            const auto pixel = image.getPixelAt(juce::roundToInt((c.x + geo.middle * std::sin(a)) * scale), juce::roundToInt((c.y - geo.middle * std::cos(a)) * scale));
            count += distance(pixel, ground) < 24 ? 1 : 0;
        }
        return count;
    }

    void armedAtFull()
    {
        using namespace oneRing;
        auto o = open();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& model = o->synth->getInterfaceModel();
        const int macro = firstMacro(model);
        expect(macro > 0, "a macro");
        if (macro == 0)
            return;
        (void) board.armMacro(macro);
        panel.frameNow();
        const auto takers = board.armRingedNames();
        const int armedSource = macroSourceOf(macro);
        Knob* taking = nullptr;
        Knob* refusing = nullptr;
        juce::String takingName, refusingName;
        for (const auto& [n, k] : cardKnobs(board))
        {
            if (k->parameter() == nullptr || ! shownOn(k, &board))
                continue;
            const bool d = (k->dashedFor() & Knob::dashArmed) != 0;
            if (taking == nullptr && d && takers.contains(n) && k->spansShown().empty())
            {
                taking = k;
                takingName = n;
            }
            if (refusing == nullptr && ! d && k->sourceShown() != armedSource)
            {
                refusing = k;
                refusingName = n;
            }
        }
        expect(taking != nullptr, "a knob that can take the armed macro");
        for (auto* k : { taking, refusing })
            if (k != nullptr)
                k->parameter()->setValueNotifyingHost(1.0f);
        panel.frameNow();
        const auto ground = board.skin().colours.plate;
        if (taking != nullptr)
        {
            const int gaps = gapsOnArc(*taking, ground);
            logMessage(takingName + " at " + juce::String(taking->value(), 3) + ": " + juce::String(gaps) + " samples of its arc in the plate's colour");
            expect(taking->value() > 0.999f, takingName + " at 100 %");
            expect(gaps > 60, takingName + ": gaps through its value arc");
        }
        if (refusing != nullptr)
        {
            const int gaps = gapsOnArc(*refusing, ground);
            logMessage(refusingName + " (cannot take it) at " + juce::String(refusing->value(), 3) + ": " + juce::String(gaps) + " samples in the plate's colour");
            expectEquals(gaps, 0, refusingName + ": no gaps");
        }
        else
            logMessage("no card knob refuses the macro in this sound; the kit test covers a knob without the cut");
        (void) board.endArm();
        panel.frameNow();
    }

    void openedNumbers()
    {
        using namespace oneRing;
        auto o = open();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& model = o->synth->getInterfaceModel();
        model.setHardwareConnected(true); // a controller: the card in hand's numbers
        expect(panel.clickForMcp("card.A.G1").startsWith("Clicked"), "VA 1 the card in hand");
        panel.frameNow();
        // 0.32.0 (D647): the › widens VA 1 while the row can; once it cannot, the card's full view opens (was the raised
        // "all settings" card at the first click)
        const bool full = openFull(panel, "card.A.G1");
        auto& unfolded = board.rack().unfolded();
        expect(full && unfolded.isVisible(), "the card's full view opened: " + lineOf(board.map(), "card.A.G1.opened"));
        // what the opened card itself draws, in its own pixels
        std::vector<juce::Point<float>> centres;
        for (auto* k : unfolded.knobs())
            if (k != nullptr && k->isVisible())
                centres.push_back(unfolded.getLocalPoint(k, k->centre()));
        std::vector<kit::DrawnPart> parts;
        {
            juce::Image image(juce::Image::ARGB, juce::jmax(1, unfolded.getWidth()), juce::jmax(1, unfolded.getHeight()), true, juce::SoftwareImageType());
            juce::Graphics g(image);
            kit::listDrawnParts(&parts);
            static_cast<coolsynth::panel::Section&>(unfolded).paintStill(g);
            kit::listDrawnParts(nullptr);
        }
        int badges = 0, placed = 0, numberTags = 0;
        for (const auto& p : parts)
        {
            if (p.kind == "badge")
            {
                ++badges;
                for (const auto& c : centres)
                    placed += (std::abs(p.area.getX() - (c.x + 12.0f)) < 0.01f && std::abs(p.area.getY() - (c.y - 28.0f)) < 0.01f) ? 1 : 0;
            }
            if (p.kind == "tag" && p.text.isNotEmpty() && p.text.containsOnly("0123456789"))
                ++numberTags;
        }
        logMessage("on the opened card: " + juce::String(badges) + " squares, " + juce::String(placed) + " at a knob's top right, "
                   + juce::String(numberTags) + " filled number tags");
        expect(badges > 0, "the controller's numbers shown");
        expectEquals(placed, badges, "each at its knob's top right, 12 right and 28 over its middle");
        expectEquals(numberTags, 0, "no filled square at the top left");
        (void) panel.clickForMcp("escape");
    }

    void standingWordsGo()
    {
        using namespace oneRing;
        auto o = open();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& model = o->synth->getInterfaceModel();
        const int macro = firstMacro(model);
        int freeKnob = 0;
        for (int n = 8; n >= 1 && freeKnob == 0; --n)
            if (model.knobKind(n) == Kind::free)
                freeKnob = n;
        if (freeKnob == 0 && macro != 4)
        {
            (void) panel.clickForMcp("macro.4.menu");
            (void) panel.clickForMcp("macro.4.menu.clear");
            panel.frameNow();
            freeKnob = model.knobKind(4) == Kind::free ? 4 : 0;
        }
        expect(freeKnob > 0, "a free place for pick mode");
        (void) panel.hoverForMcp("nothing");
        const juce::String pickWords = "click a setting to pin it";
        if (freeKnob > 0)
        {
            (void) panel.clickForMcp("macro." + juce::String(freeKnob) + ".pick");
            panel.frameNow();
            expectEquals(board.pickingKnob(), freeKnob, "pick mode");
            expect(board.hintLine().says().contains(pickWords), "its words: " + board.hintLine().says());
            (void) panel.clickForMcp("escape");
            panel.frameNow();
            logMessage("after Esc: pick mode " + juce::String(board.pickingKnob()) + ", the hint line \"" + board.hintLine().says() + "\"");
            expectEquals(board.pickingKnob(), 0, "Esc ends pick mode");
            expect(! board.hintLine().says().contains(pickWords), "its words gone from the hint line");
        }
        if (macro > 0)
        {
            (void) board.armMacro(macro);
            panel.frameNow();
            const auto armedWords = board.hintLine().says();
            (void) board.endArm();
            panel.frameNow();
            logMessage("armed: \"" + armedWords + "\"; after: \"" + board.hintLine().says() + "\"");
            expect(board.hintLine().says() != armedWords, "the armed words gone");
        }
    }

    void shadowCost()
    {
        using namespace oneRing;
        auto o = open(1);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        panel.frameNow();
        const auto timeOf = [&]
        {
            double best = 1.0e9;
            for (int i = 0; i < 7; ++i)
            {
                board.repaint();
                const double start = juce::Time::getMillisecondCounterHiRes();
                juce::Image image(juce::Image::ARGB, 1280, board.getHeight(), true, juce::SoftwareImageType());
                juce::Graphics g(image);
                board.paintEntireComponent(g, false);
                best = std::min(best, juce::Time::getMillisecondCounterHiRes() - start);
            }
            return best;
        };
        (void) timeOf(); // warm
        const bool was = kit::knobShadowOverArc();
        kit::setKnobShadowOverArc(false);
        const double without = timeOf();
        kit::setKnobShadowOverArc(true);
        const double with = timeOf();
        kit::setKnobShadowOverArc(was);
        logMessage("the whole board painted: " + juce::String(without, 2) + " ms with the arcs unshadowed, " + juce::String(with, 2)
                   + " ms with the cap's shadow over them (" + juce::String(with - without, 2) + " ms more)");
        expect(with > 0.0 && without > 0.0, "timed");
    }

private:
    /** A card knob of VA 1 not modulated in Supersaw, or null. */
    coolsynth::controls::Knob* plainKnob(coolsynth::panel::Board& board, juce::String& name)
    {
        using namespace oneRing;
        for (const auto& [n, k] : cardKnobs(board))
            if (n.startsWith("card.A.G1.") && k->rings.empty() && k->parameter() != nullptr && board.rack().routings().canBeMoved(k->parameter()->getParameterID()))
            {
                name = n;
                return k;
            }
        return nullptr;
    }

    void noSecondRing()
    {
        using namespace oneRing;
        auto o = open();
        expect(o->panel != nullptr);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& model = o->synth->getInterfaceModel();
        juce::String name;
        auto* k = plainKnob(board, name);
        const int macro = firstMacro(model);
        expect(k != nullptr && macro > 0, "an unmodulated VA 1 knob and a macro");
        if (k == nullptr || macro == 0)
            return;
        const auto id = k->parameter()->getParameterID();
        const auto c = centreOf(board, *k);
        const auto geo = kit::knobGeometry(k->look());
        const auto before = snapshot(panel);
        auto& routings = board.rack().routings();
        expect(routings.add(0, sourceOf(coolsynth::synth::v3::ModSource::env2), id, 0.3f) >= 0, "Env 2 on it");
        expect(routings.add(0, sourceOf(coolsynth::synth::v3::ModSource::lfo1), id, -0.2f) >= 0, "LFO 1 on it");
        expect(routings.add(0, macroSourceOf(macro), id, 0.25f) >= 0, "the macro on it");
        int freeKnob = 0;
        for (int n = 8; n >= 1 && freeKnob == 0; --n)
            if (model.knobKind(n) != Kind::macro)
                freeKnob = n;
        o->synth->pinToKnob(id, freeKnob - 1);
        model.setHardwareConnected(true); // a controller, so the card in hand shows its outline and its numbers
        (void) panel.clickForMcp("card.A.G1"); // the card in hand: the controller's numbers on its knobs
        (void) board.armMacro(macro);
        panel.frameNow();
        logMessage(name + ": rest dot " + (k->restDot().has_value() ? k->restDot()->toDisplayString(false) : juce::String("none")) + ", pin "
                   + juce::String(k->pinShown()) + ", dashed " + k->dashedWords() + ", spans " + juce::String(static_cast<int>(k->spansShown().size())));
        expectEquals(static_cast<int>(k->rings.size()), 3, "three modulations");
        expect(k->restDot() == ink, "several: the ink dot");
        expectEquals(k->pinShown(), freeKnob, "its pin number");
        expectEquals(board.armedMacro(), macro, "armed");
        expectEquals(k->sourceShown(), macroSourceOf(macro), "the armed macro's span on it");
        const auto after = snapshot(panel);
        // the controller's square (13 at 12 right of the middle and 28 over it) is the one thing round the ring
        const juce::Rectangle<float> square { c.x + 12.0f - 1.0f, c.y - 28.0f - 1.0f, 15.0f, 15.0f };
        int changed = 0, seen = 0;
        for (int a = 0; a < 360; a += 2)
            for (float r = geo.outer + 1.5f; r <= geo.outer + 3.0f; r += 0.75f)
            {
                const juce::Point<float> p { c.x + r * std::sin(juce::degreesToRadians(static_cast<float>(a))), c.y - r * std::cos(juce::degreesToRadians(static_cast<float>(a))) };
                if (square.contains(p))
                    continue;
                ++seen;
                // the pixel holding the point (WP36 repair: rounding took a pixel up to 1.7 nearer, where the cut's gaps
                // reach 0.6 past the ring into the cap's shadow)
                const int x = static_cast<int>(std::floor(p.x)), y = static_cast<int>(std::floor(p.y));
                if (distance(before.getPixelAt(x, y), after.getPixelAt(x, y)) > 8)
                    ++changed;
            }
        logMessage(juce::String(changed) + " of " + juce::String(seen) + " pixels 1.5 to 3 outside the ring changed");
        expectEquals(changed, 0, "no second ring, no count, no outline ring");
        const auto drawn = drawnBy(*k);
        expect(ofKind(drawn, "dashed track").size() == 1, "one dashed track");
        expect(ofKind(drawn, "pin").size() == 1, "the pin circle");
        expect(ofKind(drawn, "rest dot").size() == 1, "the rest dot");
        (void) board.endArm();
    }

    void restDot()
    {
        using namespace oneRing;
        for (int look = 1; look >= 0; --look)
        {
            auto o = open(look);
            if (o->panel == nullptr)
                return;
            auto& panel = *o->panel;
            auto& board = panel.board();
            juce::String name;
            auto* k = plainKnob(board, name);
            if (k == nullptr)
            {
                expect(false, "an unmodulated knob");
                return;
            }
            const juce::String which = look == 1 ? "Ice: " : "Fresh: ";
            expect(! k->restDot().has_value(), which + "unmodulated: none");
            expect(ofKind(drawnBy(*k), "rest dot").empty(), which + "none drawn");
            const auto id = k->parameter()->getParameterID();
            auto& routings = board.rack().routings();
            const int env2 = sourceOf(coolsynth::synth::v3::ModSource::env2), lfo1 = sourceOf(coolsynth::synth::v3::ModSource::lfo1);
            (void) routings.add(0, env2, id, 0.3f);
            panel.frameNow();
            expectEquals(static_cast<int>(k->rings.size()), 1, which + "one modulation");
            if (! k->rings.empty())
                expect(k->restDot() == k->rings.front().colour, which + "one source: its colour");
            expect(ofKind(drawnBy(*k), "rest dot").size() == 1, which + "drawn");
            (void) routings.add(0, lfo1, id, 0.2f);
            panel.frameNow();
            expect(k->restDot() == (look == 1 ? ink : juce::Colour(0xffeef3f6)), which + "several: ink (Fresh: #eef3f6)");
            for (const auto& row : rowsOf(routings, id))
                routings.setBypass(row, true);
            panel.frameNow();
            expect(! k->restDot().has_value(), which + "all bypassed: none");
            // a routing at 0 % shows none either (the knob's own rule)
            auto rings = k->rings;
            for (auto& r : rings)
                r.active = false;
            k->rings = rings;
            expect(! k->restDot().has_value(), which + "all at 0 %: none");
        }
    }

    void liveDot()
    {
        using namespace oneRing;
        auto o = open();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        int live = 0;
        for (const auto& [n, k] : cardKnobs(board))
            if (k->liveShown().has_value() || ! ofKind(drawnBy(*k), "live dot").empty())
                ++live;
        expectEquals(live, 0, "no note, no live dot");
        auto knobs = cardKnobs(board);
        if (knobs.empty())
            return;
        auto* k = knobs.front().second;
        (void) k->setLive(0.8f);
        const auto parts = drawnBy(*k);
        const auto dot = ofKind(parts, "live dot");
        expectEquals(static_cast<int>(dot.size()), 1, "one live dot");
        if (dot.size() == 1)
        {
            const auto geo = kit::knobGeometry(k->look());
            const float a = juce::degreesToRadians(-135.0f + 270.0f * 0.8f);
            const auto c = k->centre();
            expect(dot.front().area.getCentre().getDistanceFrom({ c.x + geo.middle * std::sin(a), c.y - geo.middle * std::cos(a) }) < 0.05f, "at the value in use");
        }
        (void) k->setLive(std::nullopt);
    }

    void spans()
    {
        using namespace oneRing;
        auto o = open();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& model = o->synth->getInterfaceModel();
        const int macro = firstMacro(model);
        if (macro == 0)
        {
            expect(false, "a macro");
            return;
        }
        const int source = macroSourceOf(macro);
        auto& routings = board.rack().routings();
        // 0.12.0 (WP38): the two VAs at the even share show Shape, Semitone, Fine, Octave and Level now: Pulse Width (p2)
        // and Unison (p3) hide behind their side tabs, so the macro moves the two Levels, in view. 0.32.0 (D647): the
        // same five each as the row is laid out on a load (open's asLoaded)
        (void) routings.add(0, source, "pA.g2.level", 0.4f);
        (void) routings.add(0, source, "pA.g1.level", -0.3f);
        panel.frameNow();
        (void) panel.clickForMcp("macro." + juce::String(macro));
        panel.frameNow();
        expectEquals(board.selectedMacro(), macro, "selected");
        int shown = 0;
        for (const auto& [n, k] : cardKnobs(board))
        {
            bool moves = false;
            if (k->parameter() != nullptr)
                for (const auto& r : rowsOf(routings, k->parameter()->getParameterID(), source))
                    moves = moves || (! r.bypassed && std::abs(r.amount) > 0.0f);
            const bool span = ! k->spansShown().empty() && k->sourceShown() == source;
            expect(span == moves, n + (moves ? " moved: its span" : " not moved: no span"));
            shown += span ? 1 : 0;
        }
        expect(shown >= 2, "its spans shown: " + juce::String(shown));
        const auto line = panel.describeForMcp(true);
        expect(line.contains("ONE RING: spans: "), "read_screen's ONE RING line");
        (void) panel.clickForMcp("escape");
        panel.frameNow();
        // a knob under the pointer: the reach of all its modulations together
        juce::String name;
        auto* k = plainKnob(board, name);
        if (k == nullptr)
            return;
        const auto id = k->parameter()->getParameterID();
        (void) routings.add(0, sourceOf(coolsynth::synth::v3::ModSource::env2), id, 0.2f);
        (void) routings.add(0, sourceOf(coolsynth::synth::v3::ModSource::lfo1), id, 0.1f);
        (void) routings.add(0, source, id, -0.15f);
        panel.frameNow();
        expect(k->spansShown().empty(), "no span before the pointer");
        const auto said = panel.hoverForMcp(name);
        logMessage(said.upToFirstOccurrenceOf("\n", false, false));
        expect(k->reachShown(), "hovered");
        const auto reach = k->spansShown();
        expectEquals(static_cast<int>(reach.size()), 1, "one span: the reach together");
        if (reach.size() == 1)
        {
            const float v = k->value();
            expectWithinAbsoluteError(reach.front().to - reach.front().from, 0.2f + 2.0f * 0.1f + 0.15f, 0.06f, "the swings added (in its travel; LFO 1 both ways)");
            expect(reach.front().from <= v && reach.front().to >= v, "round the value");
            expect(reach.front().colour == juce::Colour(0xffeef3f6), "several: pale");
        }
        expect(said.contains("Its reach shown: "), "the hover tool says its range");
        expect(! ofKind(drawnBy(*k), "span").empty(), "drawn");
        (void) panel.hoverForMcp("nothing");
        expect(k->spansShown().empty(), "gone with the pointer");
    }

    void dashed()
    {
        using namespace oneRing;
        auto o = open();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& model = o->synth->getInterfaceModel();
        const int macro = firstMacro(model);
        if (macro == 0)
            return;
        // a free place for pick mode (Supersaw has none): macro 4 cleared through its menu first, while nothing is armed
        int freeKnob = 0;
        for (int n = 8; n >= 1 && freeKnob == 0; --n)
            if (model.knobKind(n) == Kind::free)
                freeKnob = n;
        if (freeKnob == 0 && macro != 4)
        {
            (void) panel.clickForMcp("macro.4.menu");
            (void) panel.clickForMcp("macro.4.menu.clear");
            panel.frameNow();
            freeKnob = model.knobKind(4) == Kind::free ? 4 : 0;
        }
        expect(freeKnob > 0, "a free place for pick mode");
        (void) board.armMacro(macro);
        panel.frameNow();
        expectEquals(board.armedMacro(), macro, "armed");
        const auto takers = board.armRingedNames();
        const int armedSource = macroSourceOf(macro);
        int dashedNow = 0;
        for (const auto& [n, k] : cardKnobs(board))
        {
            const bool d = (k->dashedFor() & Knob::dashArmed) != 0;
            const bool moved = k->sourceShown() == armedSource && ! k->spansShown().empty(); // its span solid over the dashes
            expect(d == (takers.contains(n) || moved), n + (d ? " dashed" : " not dashed"));
            dashedNow += d ? 1 : 0;
            if (d)
                expect(ofKind(drawnBy(*k), "dashed track").size() == 1, n + ": its empty track dashed");
        }
        expect(dashedNow > 0, "knobs dashed: " + juce::String(dashedNow));
        expect(panel.describeForMcp(true).contains("(armed)"), "read_screen says why");
        // pick mode while armed: one mode at a time
        if (freeKnob > 0)
        {
            // while armed the "+"'s click only ends the armed state (WP35); the next starts pick mode
            auto picked = panel.clickForMcp("macro." + juce::String(freeKnob) + ".pick");
            panel.frameNow();
            expectEquals(board.armedMacro(), 0, "the click ended the armed state: " + picked.upToFirstOccurrenceOf("\n", false, false));
            if (board.pickingKnob() != freeKnob)
            {
                picked = panel.clickForMcp("macro." + juce::String(freeKnob) + ".pick");
                panel.frameNow();
            }
            expect(board.pickingKnob() == freeKnob, "pick mode: " + picked.upToFirstOccurrenceOf("\n", false, false));
            int both = 0, picks = 0;
            for (const auto& [n, k] : cardKnobs(board))
            {
                both += ((k->dashedFor() & Knob::dashArmed) != 0 && (k->dashedFor() & Knob::dashPick) != 0) ? 1 : 0;
                picks += (k->dashedFor() & Knob::dashPick) != 0 ? 1 : 0;
            }
            expectEquals(both, 0, "never two modes at once");
            expect(picks > 0, "pick mode dashes what it can pin: " + juce::String(picks));
            (void) panel.clickForMcp("escape");
            panel.frameNow();
        }
        (void) board.endArm();
        (void) board.endPick();
        panel.frameNow();
        for (const auto& [n, k] : cardKnobs(board))
            expect(k->dashedWords().isEmpty(), n + ": nothing dashed after");
        // a source dragged and held: what can take it dashed, nothing else
        juce::String chip;
        for (const auto& e : board.map().all())
            if (chip.isEmpty() && e.name.startsWith("source.") && e.name != "source.add" && ! e.name.startsWith("source.add.") && shownOn(e.component, &board))
                chip = e.name;
        const auto held = panel.dragForMcp(chip, cardKnobs(board).front().first, false);
        logMessage(held.upToFirstOccurrenceOf("\n", false, false));
        int drags = 0, others = 0;
        for (const auto& [n, k] : cardKnobs(board))
        {
            drags += (k->dashedFor() & Knob::dashDrag) != 0 ? 1 : 0;
            others += ((k->dashedFor() & Knob::dashArmed) != 0 || (k->dashedFor() & Knob::dashPick) != 0) ? 1 : 0;
        }
        expect(drags > 0, "the drag dashes its takers: " + juce::String(drags));
        expectEquals(others, 0, "no other mode with it");
        board.rack().cancelDrag();
        panel.frameNow();
        for (const auto& [n, k] : cardKnobs(board))
            expect(! (k->dashedFor() & Knob::dashDrag) != 0, n + ": undashed when the drag ends");
    }

    void dragSpan()
    {
        using namespace oneRing;
        auto o = open();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& model = o->synth->getInterfaceModel();
        const int macro = firstMacro(model);
        if (macro == 0)
            return;
        const int source = macroSourceOf(macro);
        auto& routings = board.rack().routings();
        juce::String knobName;
        auto* plain = plainKnob(board, knobName);
        expect(plain != nullptr, "an unmodulated knob in view");
        if (plain == nullptr)
            return;
        const juce::String id = plain->parameter()->getParameterID();
        expect(routings.add(0, source, id, 0.3f) >= 0, "the macro on " + knobName);
        panel.frameNow();
        (void) panel.clickForMcp("macro." + juce::String(macro));
        panel.frameNow();
        if (auto* shown = knobNamed(board, knobName))
            logMessage("before the drag: selected macro " + juce::String(board.selectedMacro()) + ", " + knobName + " shows source "
                       + juce::String(shown->sourceShown()) + " (" + juce::String(static_cast<int>(shown->spansShown().size())) + " spans), the macro's "
                       + juce::String(source) + "; " + panel.describeForMcp(true).fromFirstOccurrenceOf("ONE RING: ", false, false).upToFirstOccurrenceOf("\n", false, false));
        const auto said = panel.dragForMcp(knobName + ".span", {}, true, 0.6);
        logMessage(said);
        expect(said.startsWith("Dragged "), said);
        auto rows = rowsOf(routings, id, source);
        expect(rows.size() == 1 && std::abs(rows.front().amount - 0.6f) < 0.02f, "the amount 60 %");
        expect(o->synth->undo(), "an undo step");
        panel.frameNow();
        rows = rowsOf(routings, id, source);
        expect(rows.size() == 1 && std::abs(rows.front().amount - 0.3f) < 0.02f, "one undo step back to 30 %");
        (void) panel.clickForMcp("macro." + juce::String(macro));
        panel.frameNow();
        if (board.selectedMacro() != macro)
            (void) panel.clickForMcp("macro." + juce::String(macro));
        panel.frameNow();
        const auto zero = panel.dragForMcp(knobName + ".span", {}, true, 0.0);
        logMessage(zero);
        panel.frameNow();
        rows = rowsOf(routings, id, source);
        expect(rows.empty() || std::abs(rows.front().amount) < 0.005f, "let go at 0: removed");
        expect(board.hintLine().noticeNow().isNotEmpty(), "a notice on the hint line: " + board.hintLine().noticeNow());
        expect(o->synth->undo(), "Undo");
        panel.frameNow();
        rows = rowsOf(routings, id, source);
        expect(rows.size() == 1 && std::abs(rows.front().amount - 0.3f) < 0.02f, "Undo brings it back");
    }

    void restDotClick()
    {
        using namespace oneRing;
        auto o = open();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        juce::String name;
        auto* k = plainKnob(board, name);
        if (k == nullptr)
            return;
        auto& routings = board.rack().routings();
        (void) routings.add(0, sourceOf(coolsynth::synth::v3::ModSource::env2), k->parameter()->getParameterID(), 0.25f);
        panel.frameNow();
        const auto screen = panel.describeForMcp(true);
        expect(screen.contains(name + ".mod"), "read_screen names the rest dot " + name + ".mod");
        const auto line = screen.fromFirstOccurrenceOf(name + ".mod", false, false).upToFirstOccurrenceOf("\n", false, false);
        logMessage(name + ".mod" + line);
        expect(line.contains("rest dot, modulated by ") && line.contains("25"), "its sources and amounts: " + line);
        expect(! screen.contains(name + ".ring.1") && ! screen.contains(name + ".count"), "no .ring.N, no .count");
        const auto said = panel.clickForMcp(name + ".mod");
        logMessage(said.upToFirstOccurrenceOf("\n", false, false));
        panel.frameNow();
        expect(said.startsWith("Clicked"), said);
        auto* close = board.map().find("box.close");
        expect(close != nullptr && shownOn(close, &board), "the knob's box open");
        (void) panel.clickForMcp("box.close");
    }

    void pins()
    {
        using namespace oneRing;
        auto o = open();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& model = o->synth->getInterfaceModel();
        juce::String name;
        auto* k = plainKnob(board, name);
        if (k == nullptr)
            return;
        int freeKnob = 0;
        for (int n = 8; n >= 1 && freeKnob == 0; --n)
            if (model.knobKind(n) != Kind::macro)
                freeKnob = n;
        o->synth->pinToKnob(k->parameter()->getParameterID(), freeKnob - 1);
        model.setHardwareConnected(true); // a controller, so the card in hand shows its numbers
        (void) panel.clickForMcp("card.A.G1");
        panel.frameNow();
        expectEquals(k->pinShown(), freeKnob, "the pin number on its cap");
        expect(! k->pinLit(), "not lit");
        auto drawn = drawnBy(*k);
        const auto pin = ofKind(drawn, "pin");
        expectEquals(static_cast<int>(pin.size()), 1, "the circle drawn");
        const auto geo = kit::knobGeometry(k->look());
        if (pin.size() == 1)
        {
            expectEquals(pin.front().text, juce::String(freeKnob));
            expectWithinAbsoluteError(pin.front().area.getWidth(), geo.pin * 2.0f, 0.05f, "15.7 across");
            expect(pin.front().area.getCentre().getDistanceFrom(k->centre()) < 0.01f, "on the cap's middle");
        }
        (void) panel.hoverForMcp(name);
        panel.frameNow();
        expect(k->pinLit(), "lit with the pointer on it");
        expect(ofKind(drawnBy(*k), "pin lit").size() == 1, "drawn lit");
        {
            // 0.29.0 (the designer's note of 20 December, item 3): lit, the circle stays dark with its light digit
            juce::Image image(juce::Image::ARGB, k->getWidth() * 4, k->getHeight() * 4, true, juce::SoftwareImageType());
            {
                juce::Graphics g(image);
                g.addTransform(juce::AffineTransform::scale(4.0f));
                static_cast<juce::Component&>(*k).paint(g);
            }
            const auto c = k->centre();
            const auto edge = image.getPixelAt(juce::roundToInt((c.x - geo.pin + 1.5f) * 4.0f), juce::roundToInt(c.y * 4.0f));
            expect(distance(edge, board.skin().colours.tabOn) < 30, "lit, not inverted: the circle's edge " + edge.toDisplayString(false));
        }
        expectEquals(board.playStrip().placeLit(), freeKnob, "its strip place lit");
        expect(panel.describeForMcp(true).contains("hover"), "read_screen's hover line stays");
        (void) panel.hoverForMcp("nothing");
        panel.frameNow();
        expect(! k->pinLit(), "plain again");
        (void) panel.hoverForMcp("macro." + juce::String(freeKnob));
        panel.frameNow();
        expect(k->pinLit(), "lit with the pointer on its strip knob");
        (void) panel.hoverForMcp("nothing");
        // the controller's square on the card in hand, clear of the circle and of the ring
        const auto parts = drawnOnBoard(board);
        const auto c = centreOf(board, *k);
        bool found = false;
        for (const auto& b : ofKind(parts, "badge"))
            if (b.area.getCentre().getDistanceFrom(c) < 30.0f)
            {
                found = true;
                const auto circle = juce::Rectangle<float>(2.0f * geo.pin, 2.0f * geo.pin).withCentre(c);
                expect(! b.area.intersects(circle), "the square clear of the pin circle");
                // its nearest point to the middle, the 3 round corner taken in
                const auto corner = juce::Point<float>(b.area.getX() + 3.0f, b.area.getBottom() - 3.0f);
                expect(corner.getDistanceFrom(c) - 3.0f >= geo.outer, "the square clear of the ring: " + juce::String(corner.getDistanceFrom(c) - 3.0f, 2));
            }
        expect(found, "the controller's square on the pinned knob");
    }

    void headDot()
    {
        using namespace oneRing;
        for (int look = 1; look >= 0; --look)
        {
            auto o = open(look);
            if (o->panel == nullptr)
                return;
            auto& panel = *o->panel;
            auto& board = panel.board();
            const juce::String which = look == 1 ? "Ice: " : "Fresh: ";
            auto* lamp = board.map().find("card.A.G1.lamp");
            auto* type = board.map().find("card.A.G1.type"); // WP39: compact's small arrow before the name went
            auto* card = board.map().find("card.A.G1");
            expect(lamp != nullptr && type != nullptr && card != nullptr, which + "the lamp, the name, the card");
            if (lamp == nullptr || type == nullptr || card == nullptr)
                return;
            const auto l = board.getLocalArea(lamp->getParentComponent(), lamp->getBounds());
            const auto t = board.getLocalArea(type->getParentComponent(), type->getBounds());
            const auto plate = board.getLocalArea(card->getParentComponent(), card->getBounds());
            logMessage(which + "dot spot " + l.toString() + ", name " + t.toString() + ", card " + plate.toString());
            expect(l.getRight() <= t.getX(), which + "the dot left of the name");
            // WP40: the dot at 8, 12 across, the name 6 after it, at 26 of the card (its spot 2 before it)
            expectEquals(t.getX() - plate.getX(), 24, which + "the name's spot at 26 - 2");
            bool dot = false;
            for (const auto& d : ofKind(drawnOnBoard(board), "power dot"))
                if (l.toFloat().contains(d.area.getCentre()))
                {
                    dot = true;
                    expectWithinAbsoluteError(d.area.getWidth(), 12.0f, 0.01f, which + "12 across");
                    expectWithinAbsoluteError(d.area.getX() - static_cast<float>(plate.getX()), 9.0f, 1.0f, which + "on the screen's left edge");
                }
            expect(dot, which + "drawn in its spot");
            const int offBefore = countOf(panel.describeForMcp(true), "slot off");
            const auto said = panel.clickForMcp("card.A.G1.lamp");
            expect(said.startsWith("Clicked"), which + said);
            panel.frameNow();
            const int offAfter = countOf(panel.describeForMcp(true), "slot off");
            expect(offAfter > offBefore, which + "switched off: " + juce::String(offBefore) + " -> " + juce::String(offAfter) + " knobs read slot off");
        }
    }

    void screensAndOutline()
    {
        using namespace oneRing;
        auto o = open();
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        o->synth->getInterfaceModel().setHardwareConnected(true); // a controller, so the card in hand shows its outline
        (void) panel.clickForMcp("card.A.G1");
        panel.frameNow();
        // every screen's own paint (the curve) leaves the four corners outside the 5 round glass empty; a screen is
        // the component whose own paint notes "screen clip"
        std::vector<juce::Component*> found;
        std::function<void(juce::Component&)> look = [&](juce::Component& c)
        {
            if (! c.isVisible())
                return;
            if (c.getWidth() > 20 && c.getHeight() > 10 && dynamic_cast<coolsynth::panel::Section*>(&c) == nullptr)
                if (! ofKind(drawnBy(c), "screen clip").empty())
                    found.push_back(&c);
            for (auto* child : c.getChildren())
                look(*child);
        };
        for (auto* child : board.getChildren())
            look(*child);
        int screens = 0;
        for (auto* s : found)
                {
                    juce::Image image(juce::Image::ARGB, s->getWidth(), s->getHeight(), true, juce::SoftwareImageType());
                    {
                        juce::Graphics g(image);
                        s->paint(g);
                    }
                    int drawn = 0;
                    for (int y = 0; y < image.getHeight(); ++y)
                        for (int x = 0; x < image.getWidth(); ++x)
                            drawn += image.getPixelAt(x, y).getAlpha() > 0 ? 1 : 0;
                    if (drawn == 0)
                        continue;
                    ++screens;
                    const int w = image.getWidth() - 1, h = image.getHeight() - 1;
                    for (const auto& p : { juce::Point<int>(1, 1), juce::Point<int>(w - 1, 1), juce::Point<int>(1, h - 1), juce::Point<int>(w - 1, h - 1), juce::Point<int>(0, h), juce::Point<int>(w, h) })
                        expectEquals(static_cast<int>(image.getPixelAt(p.x, p.y).getAlpha()), 0, "a screen " + s->getBounds().toString() + ": nothing at " + p.toString());
                }
        expect(screens > 0, "screens with a curve: " + juce::String(screens));
        // the card in hand's outline: inside its plate
        auto* card = board.map().find("card.A.G1");
        if (card == nullptr)
            return;
        const auto plate = board.getLocalArea(card->getParentComponent(), card->getBounds()).toFloat();
        bool outline = false;
        for (const auto& d : ofKind(drawnOnBoard(board), "outline"))
            if (d.area.intersects(plate))
            {
                outline = true;
                expect(plate.contains(d.area), "inside the plate: " + d.area.toString() + " in " + plate.toString());
            }
        expect(outline, "the outline drawn");
        const auto image = snapshot(panel);
        const auto edge = image.getPixelAt(juce::roundToInt(plate.getCentreX()), static_cast<int>(std::floor(plate.getY() + 1.0f))); // the stroke's 0 to 2
        expect(distance(edge, board.skin().colours.ink) < 40, "ink in the plate's top 2: " + edge.toDisplayString(false));
    }

    void spacing()
    {
        using namespace oneRing;
        for (int look = 1; look >= 0; --look)
        {
            auto o = open(look);
            if (o->panel == nullptr)
                return;
            auto& panel = *o->panel;
            auto& board = panel.board();
            const juce::String which = look == 1 ? "Ice: " : "Fresh: ";
            std::map<juce::String, std::vector<juce::Point<float>>> byCard;
            // an upright switch in a knob's place (the EG card's Target, 0.19.0, D582) stands where the designer drew it,
            // its pill 5 right of the knob's middle: EgTargetWheelTests holds it there (0.20.0, D588)
            for (const auto& [n, k] : cardKnobs(board))
                if (k->look().size > 30.0f && ! k->pill)
                    byCard[n.upToLastOccurrenceOf(".knob.", false, false)].push_back(centreOf(board, *k));
            int checked = 0;
            for (auto& [card, centres] : byCard)
            {
                std::sort(centres.begin(), centres.end(), [](auto a, auto b) { return a.x < b.x; });
                for (std::size_t i = 1; i < centres.size(); ++i)
                    if (std::abs(centres[i].y - centres[i - 1].y) < 1.0f)
                    {
                        expectWithinAbsoluteError(centres[i].x - centres[i - 1].x, 54.0f, 0.51f, which + card + ": 54 apart");
                        ++checked;
                    }
            }
            expect(checked > 4, which + "neighbours checked: " + juce::String(checked));
            // the Arp lane's knobs
            std::vector<float> arp;
            for (const auto& e : board.map().all())
                if (e.name.startsWith("arp."))
                    if (auto* k = dynamic_cast<Knob*>(e.component); k != nullptr && shownOn(k, &board))
                        arp.push_back(centreOf(board, *k).x);
            std::sort(arp.begin(), arp.end());
            for (std::size_t i = 1; i < arp.size(); ++i)
                if (arp[i] - arp[i - 1] < 60.0f && arp[i] - arp[i - 1] > 40.0f)
                    expectWithinAbsoluteError(arp[i] - arp[i - 1], 54.0f, 0.51f, which + "the Arp lane's knobs 54 apart");
            // a warm paint of the whole board makes no picture: no blur in a paint
            (void) snapshot(panel);
            const int before = kit::knobPicturesMade();
            (void) snapshot(panel, false);
            expectEquals(kit::knobPicturesMade() - before, 0, which + "no picture made in a warm paint");
        }
    }
};

// ---- The pictures --------------------------------------------------------------------------------------------------

class OneRingPictureTests final : public juce::UnitTest
{
public:
    OneRingPictureTests() : juce::UnitTest("PanelSnapshot (0.11.1, WP36): the one-ring look's pictures", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("panel-look-*.png, Ice then Fresh");
        for (int look = 1; look >= 0; --look)
            pictures(look);
    }

private:
    static juce::Image crop(coolsynth::panel::Board& board, juce::Rectangle<int> area, float zoom)
    {
        return board.createComponentSnapshot(area.getIntersection(board.getLocalBounds()), true, zoom);
    }

    static juce::Rectangle<int> areaOf(coolsynth::panel::Board& board, const juce::String& name)
    {
        if (auto* c = board.map().find(name))
            return board.getLocalArea(c->getParentComponent(), c->getBounds());
        return {};
    }

    void pictures(int look)
    {
        using namespace oneRing;
        auto o = open(look);
        if (o->panel == nullptr)
            return;
        auto& panel = *o->panel;
        auto& board = panel.board();
        auto& model = o->synth->getInterfaceModel();
        auto& routings = board.rack().routings();
        const int macro = firstMacro(model);
        const int source = macro > 0 ? macroSourceOf(macro) : 0;
        const int env2 = sourceOf(coolsynth::synth::v3::ModSource::env2), lfo1 = sourceOf(coolsynth::synth::v3::ModSource::lfo1);
        // VA 1: knob 2 by one source, 3 and 4 by three (4 while a note plays), 5 pinned, 6 pinned and modulated; VA 2
        // switched off (idle) with its first knob locked; VA 1 the card in hand
        const auto id = [](int knob) { return "pA.g1.p" + juce::String(knob); };
        (void) routings.add(0, env2, id(2), 0.3f);
        for (int k : { 3, 4 })
        {
            (void) routings.add(0, env2, id(k), 0.25f);
            (void) routings.add(0, lfo1, id(k), -0.2f);
            if (source > 0)
                (void) routings.add(0, source, id(k), 0.3f);
        }
        if (source > 0)
            (void) routings.add(0, source, "pA.g2.p2", 0.4f);
        (void) routings.add(0, lfo1, id(6), 0.2f);
        int freeKnob = 0;
        for (int n = 8; n >= 1 && freeKnob == 0; --n)
            if (model.knobKind(n) != Kind::macro)
                freeKnob = n;
        if (freeKnob > 1)
        {
            o->synth->pinToKnob(id(5), freeKnob - 1);
            o->synth->pinToKnob(id(6), freeKnob - 2);
        }
        o->synth->setLocked("pA.g2.p1", true);
        // panel-look-knobs (WP36 repair): a row of real knobs, one per state, each cut from the board at 2x
        std::vector<std::pair<juce::String, juce::Image>> cells;
        const auto cutOut = [&](const juce::String& state, Knob* k)
        {
            expect(k != nullptr, state + ": its knob shown");
            if (k == nullptr)
                return;
            const auto c = centreOf(board, *k);
            cells.emplace_back(state, crop(board, { juce::roundToInt(c.x) - 32, juce::roundToInt(c.y) - 34, 64, 78 }, 2.0f));
        };
        const auto cell = [&](const juce::String& state, const juce::String& knob) { cutOut(state, knobNamed(board, knob)); };
        const auto idOf = [](Knob* k) { return k != nullptr && k->parameter() != nullptr ? k->parameter()->getParameterID() : juce::String(); };
        (void) panel.clickForMcp("card.A.G1");
        panel.frameNow();
        cell("plain", "card.A.G1.knob.1");
        // WP36 last round: each state set through the knob shown, by its own setting (pA.g1.pN is not the Nth knob shown)
        // 0.12.0 (WP38): VA 1 at the even share shows Shape, Semitone, Fine, Octave and Level now; of those only Shape
        // and Level take modulation (Fine and Octave were Detune and Level): one source on Shape (knob 1, its plain
        // cell already cut), several on Level (knob 5)
        auto* level = knobNamed(board, "card.A.G1.knob.1");
        auto* detune = knobNamed(board, "card.A.G1.knob.5");
        if (const auto levelId = idOf(level); levelId.isNotEmpty() && rowsOf(routings, levelId).empty())
            expect(routings.add(0, env2, levelId, 0.3f) >= 0, "one source on " + levelId);
        if (const auto detuneId = idOf(detune); detuneId.isNotEmpty())
            for (const int s : { env2, lfo1, source })
                if ((s != source || macro > 0) && rowsOf(routings, detuneId, s).empty())
                    (void) routings.add(0, s, detuneId, s == lfo1 ? -0.2f : 0.25f);
        panel.frameNow();
        logMessage("the knobs row: " + idOf(level) + " (" + (level != nullptr ? level->name : juce::String()) + ") "
                   + juce::String(static_cast<int>(rowsOf(routings, idOf(level)).size())) + " routing, " + idOf(detune) + " ("
                   + (detune != nullptr ? detune->name : juce::String()) + ") " + juce::String(static_cast<int>(rowsOf(routings, idOf(detune)).size())));
        expectEquals(static_cast<int>(rowsOf(routings, idOf(level)).size()), 1, "one source: exactly one routing");
        // several sources: what the cell shows, at least two moving it and the rest dot in ink (Fresh: pale); each named
        int moving = 0;
        juce::StringArray named;
        const auto sourceNames = routings.sourceNames();
        for (const auto& row : rowsOf(routings, idOf(detune)))
        {
            moving += row.bypassed || row.amount == 0.0f ? 0 : 1;
            named.add(sourceNames[row.source] + " " + juce::String(row.amount, 2)
                      + (row.kind == coolsynth::ui::RoutingRow::Kind::builtIn ? " (built in)" : row.kind == coolsynth::ui::RoutingRow::Kind::matrix ? " (matrix row " + juce::String(row.index + 1) + ")" : " (effect route)"));
        }
        logMessage("the several-sources knob's routings: " + named.joinIntoString(", "));
        expect(moving >= 2, "several sources: " + juce::String(moving) + " moving " + (detune != nullptr ? detune->name : juce::String("it")));
        expect(detune != nullptr && detune->restDot() == (look == 1 ? ink : juce::Colour(0xffeef3f6)), "several: the rest dot in ink (Fresh: pale)");
        cutOut("one source", level);
        cutOut("several sources", detune);
        if (detune != nullptr)
            (void) detune->setLive(0.72f);
        cutOut("several, a note playing", detune);
        if (detune != nullptr)
            (void) detune->setLive(std::nullopt);
        // the pinned cells on the opened card, where VA 1's pinned Spread (id 5) and Mix (id 6, LFO 1 on it) are
        // 0.32.0 (D647): its full view, reached by the › once the row cannot widen VA 1 further
        expect(openFull(panel, "card.A.G1"), "VA 1's full view");
        Knob* pinnedOnly = nullptr;
        Knob* pinnedMoved = nullptr;
        for (auto* k : board.rack().unfolded().knobs())
        {
            const auto setting = idOf(k);
            if (k == nullptr || ! k->isVisible() || setting.isEmpty() || model.pinnedKnobOf(setting) <= 0)
                continue;
            const bool moved = ! rowsOf(routings, setting).empty();
            if (moved && pinnedMoved == nullptr)
                pinnedMoved = k;
            if (! moved && pinnedOnly == nullptr)
                pinnedOnly = k;
        }
        logMessage("the opened card's pinned knobs: " + (pinnedOnly != nullptr ? pinnedOnly->name + " pin " + juce::String(pinnedOnly->pinShown()) : juce::String("none"))
                   + ", modulated " + (pinnedMoved != nullptr ? pinnedMoved->name + " pin " + juce::String(pinnedMoved->pinShown()) : juce::String("none")));
        cutOut("pinned", pinnedOnly);
        cutOut("pinned, modulated", pinnedMoved);
        (void) panel.clickForMcp("escape");
        panel.frameNow();
        // 0.32.0 (D647): widening VA 1 folded VA 2; the rows as loaded again for the cells and pictures after
        asLoaded(*o->synth, panel);
        cell("locked", "card.A.G2.knob.1");
        (void) panel.clickForMcp("card.A.G2.lamp");
        (void) panel.clickForMcp("card.A.G1");
        panel.frameNow();
        cell("idle (switched off)", "card.A.G2.knob.3");
        model.setHardwareConnected(true); // a controller: the card in hand's outline and its numbered squares
        panel.frameNow();
        cell("card in hand: number", "card.A.G1.knob.1");
        if (macro > 0)
        {
            // a knob that can take the armed macro, at 100 %: its whole ring cut; set back after
            (void) board.armMacro(macro);
            panel.frameNow();
            const auto takers = board.armRingedNames();
            juce::String full;
            for (const auto& [n, k] : cardKnobs(board))
                if (full.isEmpty() && n.startsWith("card.A.G1.") && takers.contains(n) && k->spansShown().empty() && k->parameter() != nullptr)
                    full = n;
            if (auto* k = knobNamed(board, full); k != nullptr)
            {
                const float was = k->parameter()->getValue();
                k->parameter()->setValueNotifyingHost(1.0f);
                panel.frameNow();
                cell("armed macro, 100 %", full);
                k->parameter()->setValueNotifyingHost(was);
            }
            (void) board.endArm();
            panel.frameNow();
            // a selected source's span
            (void) panel.clickForMcp("macro." + juce::String(macro));
            panel.frameNow();
            cell("selected source's span", "card.A.G1.knob.5"); // 0.12.0 (WP38): the several-sources knob is Level, knob 5
            (void) panel.clickForMcp("escape");
            panel.frameNow();
        }
        {
            const int w = 128, h = 156, caption = 34;
            juce::Image row(juce::Image::ARGB, w * static_cast<int>(cells.size()), h + caption, true, juce::SoftwareImageType());
            juce::Graphics g(row);
            g.fillAll(board.skin().colours.plate);
            g.setFont(kit::cssFont(kit::Face::labelBold, 13.0f));
            for (std::size_t i = 0; i < cells.size(); ++i)
            {
                const int x = w * static_cast<int>(i);
                g.drawImageAt(cells[i].second, x, 0);
                g.setColour(board.skin().colours.ink);
                g.drawFittedText(cells[i].first, x + 2, h + 2, w - 4, caption - 4, juce::Justification::centredTop, 2);
            }
            savePicture(*this, row, "knobs", look);
        }
        panel.frameNow();
        savePicture(*this, snapshot(panel), "open", look);
        auto sources = areaOf(board, "card.A.G1").getUnion(areaOf(board, "card.A.G2")).expanded(12);
        savePicture(*this, crop(board, sources, 2.0f), "sources", look);
        // a selected source: the macro's spans
        if (macro > 0)
        {
            (void) panel.clickForMcp("macro." + juce::String(macro));
            savePicture(*this, snapshot(panel), "source-selected", look);
            (void) panel.clickForMcp("escape");
        }
        // the pointer on the knob with three sources
        (void) panel.hoverForMcp("card.A.G1.knob.5"); // 0.12.0 (WP38): Level, knob 5 (was Detune, knob 3)
        savePicture(*this, crop(board, areaOf(board, "card.A.G1").expanded(8), 2.0f), "hover", look);
        (void) panel.hoverForMcp("nothing");
        if (macro > 0)
        {
            (void) board.armMacro(macro);
            savePicture(*this, snapshot(panel), "armed", look);
            (void) board.endArm();
        }
        int pick = 0;
        for (int n = 1; n <= 8 && pick == 0; ++n)
            if (model.knobKind(n) == Kind::free)
                pick = n;
        const bool unpinned = pick == 0; // none free: macro 4 cleared for the picture (one undo step), taken back after
        juce::String kinds;
        for (int n = 1; n <= 8; ++n)
            kinds << juce::String(static_cast<int>(model.knobKind(n))) << " ";
        logMessage("the eight's kinds before the pick picture: " + kinds);
        if (unpinned)
        {
            (void) panel.clickForMcp("macro.4.menu");
            logMessage(panel.clickForMcp("macro.4.menu.clear").upToFirstOccurrenceOf("\n", false, false));
            panel.frameNow();
            if (model.knobKind(4) == Kind::free)
                pick = 4;
        }
        expect(pick > 0, "a free place for the pick picture");
        if (pick > 0)
        {
            (void) panel.clickForMcp("macro." + juce::String(pick) + ".pick");
            savePicture(*this, snapshot(panel), "pick", look);
            (void) panel.clickForMcp("escape");
        }
        if (unpinned && pick > 0)
        {
            (void) o->synth->undo();
            panel.frameNow();
        }
        // WP36 repair: pick mode ended by the Esc above, its words gone from the hint line (they stayed, the pointer on nothing)
        logMessage("before the opened picture: pick mode " + juce::String(board.pickingKnob()) + ", the hint line \"" + board.hintLine().says() + "\"");
        expectEquals(board.pickingKnob(), 0, "pick mode over");
        expect(! board.hintLine().says().contains("click a setting to pin it"), "pick mode's words gone");
        expect(openFull(panel, "card.A.G1"), "VA 1's full view for the picture"); // 0.32.0 (D647)
        savePicture(*this, snapshot(panel), "opened", look);
        (void) panel.clickForMcp("escape");
        panel.frameNow();
        asLoaded(*o->synth, panel);
        if (auto* strip = &board.playStrip().macroStrip())
        {
            const auto area = board.getLocalArea(strip->getParentComponent(), strip->getBounds());
            savePicture(*this, crop(board, area, 2.0f), "pinned", look);
        }
        (void) panel.clickForMcp("lid");
        // 0.25.0 (D604): the closed lid became the Editor view hidden with the Play view's lanes shown
        if (! o->synth->getViewState().playOpen)
            (void) panel.clickForMcp("view.play");
        savePicture(*this, snapshot(panel), "closed", look);
    }
};

// ---- The cards that show fewer knobs at the 54 pitch ---------------------------------------------------------------

class OneRingFitTests final : public juce::UnitTest
{
public:
    OneRingFitTests() : juce::UnitTest("WP36: the knobs each card type shows at 1, 2 and 3 cards a lane, 54 against 52", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("Every source, filter and effect type, one to three of it in its lane (layer A, no master effects)");
        compare();
    }

private:
    using Cell = coolsynth::panel::effectsRow::Cell;
    using Fit = coolsynth::panel::effectsRow::Fit;

    /** 0.32.0 (D647): the rule a row is laid out with as a sound loads (Rack.cpp's effectsRow::loadLayout, word for word)
        with `pitch` a knob: every card at four knobs (or all it has), the side column's 21 on every card not folded;
        folding from the right while over; then from the left one knob more each in turn while it fits and the card
        still hides settings. Before 0.32.0 the copy was the even-share rule (effectsRow::fit up to 0.31.0), gone. */
    static std::vector<Fit> fitAt(const std::vector<Cell>& cells, float space, float pitch)
    {
        namespace row = coolsynth::panel::effectsRow;
        std::vector<Fit> fits(cells.size());
        const auto placesAt = [&cells](std::size_t i) { return juce::jmax(1, cells[i].places); };
        const auto total = [&]
        {
            float w = 0.0f;
            for (std::size_t i = 0; i < fits.size(); ++i)
            {
                fits[i].tab = ! fits[i].slim;
                w += (i > 0 ? row::gap : 0.0f) + (fits[i].slim ? row::slimWidth : row::base + pitch * static_cast<float>(fits[i].knobs) + row::tabWidth);
            }
            return w;
        };
        for (std::size_t i = 0; i < cells.size(); ++i)
            fits[i].knobs = juce::jmin(4, placesAt(i));
        for (std::size_t i = cells.size(); i-- > 1 && total() > space;)
            fits[i].slim = true;
        while (! cells.empty() && total() > space && fits[0].knobs > 1)
            --fits[0].knobs;
        if (! cells.empty() && total() > space)
            fits[0].slim = true;
        for (bool grew = true; grew;)
        {
            grew = false;
            for (std::size_t i = 0; i < cells.size(); ++i)
            {
                if (fits[i].slim || fits[i].knobs >= placesAt(i))
                    continue;
                ++fits[i].knobs;
                if (total() > space)
                    --fits[i].knobs;
                else
                    grew = true;
            }
        }
        (void) total();
        return fits;
    }

    static int placesOf(const coolsynth::panel::mainKnobs::Settings& s)
    {
        if (! s.rest.empty())
            return 4 + static_cast<int>(s.rest.size());
        int last = 0;
        for (std::size_t k = 0; k < 4; ++k)
            if (s.main[k].id.isNotEmpty())
                last = static_cast<int>(k) + 1;
        return juce::jmax(1, last);
    }

    void compare()
    {
        using namespace coolsynth::panel;
        auto synth = std::make_unique<SynthAudioProcessor>();
        auto& model = synth->getInterfaceModel();
        auto& state = synth->getValueTreeState();
        juce::StringArray fewer;
        int typesSeen = 0;
        for (const int section : { 0, 1, 3 })
        {
            const auto slots = model.slotsOf(section, 0);
            if (slots.size() < 3)
                continue;
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slots[0].typeId));
            if (choice == nullptr)
                continue;
            const auto kind = section == 0 ? mainKnobs::Kind::source : section == 1 ? mainKnobs::Kind::filter : mainKnobs::Kind::effect;
            for (int t = 1; t < choice->choices.size(); ++t)
            {
                const auto type = choice->choices[t];
                ++typesSeen;
                for (int n = 1; n <= 3; ++n)
                {
                    std::vector<Cell> cells;
                    std::vector<int> order;
                    for (int i = 0; i < n; ++i)
                    {
                        Cell c;
                        c.card = "A." + juce::String(i);
                        c.places = placesOf(mainKnobs::settingsOf(state, kind, slots[static_cast<std::size_t>(i)].typeId.upToLastOccurrenceOf(".", false, false), type));
                        cells.push_back(c);
                    }
                    // the spaces Rack.cpp gives each lane (0.25.0's lanes, 0.32.0): the left lane's cards' room 840 (874 less
                    // its strip's 28 and the pad's 6) less its "+" while the lane is not full (22 and the gap of 6; the
                    // Sources' "+" may run 2 into the margin) and, Sources only, a combine block between two sources (60
                    // and 6 each side, less the gap: 66); the layer's effects the same 840 less their "+" (6 + 22), no
                    // master effect so no halves
                    float space = 0.0f;
                    if (section == 3)
                        space = 840.0f - 28.0f;
                    else
                        space = 840.0f - (n < 3 ? (section == 0 ? 26.0f : 28.0f) : 0.0f) - (section == 0 ? 66.0f * static_cast<float>(n - 1) : 0.0f);
                    for (int i = 0; i < n; ++i)
                        order.push_back(i);
                    // a row none of whose cards has a size yet: fit lays it out as a load does (loadLayout); `order` unread
                    const auto now = effectsRow::fit(cells, order, space, section == 3);
                    const auto before = fitAt(cells, space, 52.0f); // the same rule at 0.11.0's 52 a knob
                    const auto check = fitAt(cells, space, 54.0f);  // WP36: 54 a knob, the copy of the rule in use
                    expect(now == effectsRow::loadLayout(cells, space), "fit on a fresh row is the load layout");
                    expect(effectsRow::widthOf(now) <= space, "the row within its room: " + juce::String(effectsRow::widthOf(now)) + " of " + juce::String(space));
                    for (std::size_t i = 0; i < cells.size(); ++i)
                    {
                        expectEquals(check[i].knobs, now[i].knobs, "the copied rule at 54 agrees with the lane's");
                        expect(check[i].slim == now[i].slim, "the copied rule at 54 folds the lane's");
                        if ((! now[i].slim && ! before[i].slim && now[i].knobs < before[i].knobs) || (now[i].slim && ! before[i].slim))
                            fewer.add(juce::String(section == 0 ? "source " : section == 1 ? "filter " : "effect ") + type + " x" + juce::String(n) + " card "
                                      + juce::String(i + 1) + ": " + effectsRow::word(before[i]) + " -> " + effectsRow::word(now[i]) + " of "
                                      + juce::String(cells[i].places));
                    }
                }
            }
        }
        logMessage(juce::String(typesSeen) + " types; showing fewer knobs at 54:");
        for (const auto& line : fewer)
            logMessage("  " + line);
        expect(typesSeen > 10, "the types walked");
    }
};

static OneRingKitTests oneRingKitTests;
static OneRingFitTests oneRingFitTests;
static OneRingPanelTests oneRingPanelTests;
static OneRingPictureTests oneRingPictureTests;
