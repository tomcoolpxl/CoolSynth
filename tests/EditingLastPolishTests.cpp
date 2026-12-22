// The editing review's bundle 7 (WP15, docs/design/interface-packages/WP15-ux-review-editing.md, "Polish"): its last five
// points. Normalize idle with its reason on a built-in instrument and a player's file's gain shown; the tab menu's Copy
// to, Swap, Double and Octave say what they did on the hint line; no effect card moves under the resting pointer; the
// knobs' names and values measured and raised where the cards hold them; a Sample slot's instrument kept by name in saved
// sounds and projects. Group "Interface". The processors and the editor live on the heap (MSVC Debug frames).

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/InterfaceModel.h"
#include "parameters/v3/PartParameters.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Announcer.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/MainKnobs.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"
#include "presets/PatchState.h"
#include "presets/SampleKeys.h"
#include "ui/controls/Knob.h"
#include "ui/kit/Fonts.h"
#include "ui/kit/Text.h"

#if JUCE_MSVC
 #define LAST_POLISH_APART __declspec(noinline)
#else
 #define LAST_POLISH_APART
#endif

namespace
{
    namespace kit = coolsynth::kit;
    namespace keys = coolsynth::presets::sampleKeys;
    using coolsynth::controls::Knob;

    int presetNamed(const juce::String& wanted)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == wanted)
                return i;
        return -1;
    }

    int typeIndexOf(SynthAudioProcessor& synth, const juce::String& typeId, const juce::String& type)
    {
        auto* c = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(typeId));
        return c != nullptr ? c->choices.indexOf(type) : -1;
    }

    struct Open
    {
        std::unique_ptr<SynthAudioProcessor> synth;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        PanelEditor* panel = nullptr;
    };

    /** The editor on a sound with the lid open on layer A; null when it is no panel. */
    Open openOnLayerA(const juce::String& sound = "Supersaw")
    {
        Open o;
        o.synth = std::make_unique<SynthAudioProcessor>();
        o.synth->setCurrentProgram(juce::jmax(0, presetNamed(sound)));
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

    juce::String lineOf(const coolsynth::panel::UiMap& map, const juce::String& name)
    {
        for (const auto& e : map.all())
            if (e.name == name)
                return e.valueText ? e.valueText() : juce::String();
        return {};
    }

    /** A part of the board pictured at 200 %, both looks, as panel-<name>.png and panel-<name>-ice.png. */
    bool picture(coolsynth::panel::Board& board, PanelEditor& panel, juce::Rectangle<int> area, const juce::String& name)
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
        bool ok = true;
        for (int t = 0; t < 2; ++t)
        {
            board.setSkin(t, true);
            panel.frameNow();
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

    juce::MemoryBlock blockOf(const juce::XmlElement& xml)
    {
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary(xml, block);
        return block;
    }

    void restore(SynthAudioProcessor& synth, const juce::MemoryBlock& block) { synth.setStateInformation(block.getData(), static_cast<int>(block.getSize())); }

    /** The list of now with one instrument put in its middle, before Kalimba and Cellos: what a later version could ship. */
    juce::StringArray listWithOneInTheMiddle()
    {
        auto list = keys::listNow();
        list.insert(list.indexOf("Steinway Grand") + 1, "Test Celesta");
        return list;
    }
}

class EditingLastPolishTests final : public juce::UnitTest
{
public:
    EditingLastPolishTests() : juce::UnitTest("Editing (WP15 bundle 7): Normalize's reason and gain, the layer notices, the effects held, the knobs' lettering, the Sample by name", "Interface") {}

    LAST_POLISH_APART void normalize()
    {
        beginTest("Normalize: idle with its reason on a built-in instrument; with a player's file the gain it was levelled by, on its hint and the file's");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& synth = *o.synth;
        auto& board = o.panel->board();
        auto& map = board.map();
        auto& model = synth.getInterfaceModel();
        const juce::String dot(juce::CharPointer_UTF8(" \xc2\xb7 "));
        model.setSlotType(0, 0, 0, typeIndexOf(synth, "pA.g1.type", "Sample"));
        o.panel->frameNow();
        expectEquals(model.idleReason("pA.g1.norm"), juce::String("built-in instrument"), "a built-in instrument: Normalize does nothing");
        expectEquals(model.idleReason("pA.g1.p2"), juce::String(), "the card's other settings stay lit");
        // 0.11.0 (WP34): was "N more"; WP39: .grow (.arrow its alias). 0.32.0 (D647): the › widens the card first and
        // opens its full view once the row has no room; Normalize, a switch, stands on the full view's head line
        // (card.A.G1.opened.head.Normalize), no longer a knob: its idle reason and its file's gain are asked of that
        // switch's hint and line
        for (int i = 0; i < 6 && board.rack().unfolded().source() == nullptr; ++i)
            expect(o.panel->clickForMcp("card.A.G1.grow").startsWith("Clicked"), "opened by its bigger arrow");
        o.panel->frameNow();
        // the full view makes its head anew when its card changes, so the switch is looked up again each time
        const juce::String nameText("card.A.G1.opened.head.Normalize");
        const auto hintNow = [&] { auto* c = map.find(nameText); return c != nullptr ? c->getHelpText() : juce::String("(no " + nameText + ")"); };
        auto* k = map.find(nameText);
        expect(k != nullptr && k->isVisible(), "Normalize's switch on the full view's head line");
        if (k == nullptr)
            return;
        expect(hintNow().contains(dot + "idle: built-in instrument"), "its hint says why it is idle: " + hintNow());
        expect(lineOf(map, nameText).contains("idle: built-in instrument"), lineOf(map, nameText));
        expect(picture(board, *o.panel, onBoard(board, *k).expanded(60, 10), "normalize-idle"));

        // the player's file: lit, and the gain it was levelled by on its hint and its line, On or Off
        synth.setUserFile(0, 1, "Lastpolish/Mine.wav");
        o.panel->frameNow();
        expect(hintNow().contains("gain: measuring"), "while it is measured: " + hintNow());
        synth.levelUserFilesNow(); // measured (no such file: nothing to level), then a gain as a sound would bring it
        synth.setUserFileGain(0, 1, 3.3f);
        o.panel->frameNow();
        expectEquals(model.idleReason("pA.g1.norm"), juce::String(), "the player's file: Normalize works");
        expect(! lineOf(map, nameText).contains("idle"), "lit: " + lineOf(map, nameText));
        // 0.11.0 (WP34 bundle 3): the card by its name, "A · Sample", not "A · G1 Sample" (one Sample in A, unnumbered)
        expect(hintNow().startsWith("A" + dot + "Sample") && hintNow().contains("gain +3.3 dB"), hintNow());
        expect(lineOf(map, nameText).contains("gain +3.3 dB"), lineOf(map, nameText));
        auto* norm = synth.getValueTreeState().getParameter("pA.g1.norm");
        norm->setValueNotifyingHost(0.0f);
        o.panel->frameNow();
        expect(hintNow().contains("gain +3.3 dB when on"), hintNow());
        norm->setValueNotifyingHost(1.0f);
        synth.setUserFileGain(0, 1, -12.0f);
        o.panel->frameNow();
        expect(hintNow().contains("gain -12.0 dB"), hintNow());
        // the file's own hint and line: its name, then the gain. 0.11.0 (WP34): the card is open, so its knobs' lines
        // are card.A.G1.opened.knob.N (card.A.G1.knob.N only leads there)
        if (auto* file = map.find("card.A.G1.opened.knob.1"))
        {
            expect(file->getHelpText().contains("gain -12.0 dB"), file->getHelpText());
            expect(lineOf(map, "card.A.G1.opened.knob.1").contains("gain -12.0 dB"), lineOf(map, "card.A.G1.opened.knob.1"));
        }
        else
            expect(false, "card.A.G1.opened.knob.1");
        if (auto* again = map.find(nameText))
            expect(picture(board, *o.panel, onBoard(board, *again).expanded(60, 10), "normalize-gain"));
        o.editor.reset();
    }

    /** Opens layer A's tab menu and clicks `row` by name; the hint line's words after it. */
    juce::String fromTabMenu(Open& o, const juce::String& row)
    {
        expect(o.panel->clickForMcp("tab.layerA.menu").startsWith("Clicked"), "the tab's menu");
        const auto clicked = o.panel->clickForMcp("tab.layerA.menu." + row);
        expect(clicked.startsWith("Clicked"), row + ": " + clicked);
        o.panel->frameNow();
        return o.panel->board().hintLine().says();
    }

    LAST_POLISH_APART void layerNotices()
    {
        beginTest("The tab menu's Copy to, Swap, Double and Octave say on the hint line what they did and to which layer; Double what it sets");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& board = o.panel->board();
        auto said = fromTabMenu(o, "Copy to Layer B"); // 0.32.0 (D647): the row's words "Copy to Layer B"
        expect(said.startsWith("Copied layer A to layer B"), said);
        said = fromTabMenu(o, "Swap A and B");
        expect(said.startsWith("Swapped layers A and B"), said);
        said = fromTabMenu(o, "Double");
        expect(said.startsWith("Doubled A onto B") && said.contains("Detune 14.0 ct") && said.contains("Spread 50 %") && said.contains("both levels 3 dB down"), said);
        said = fromTabMenu(o, "Other layer: octave down");
        expect(said.startsWith("Copied A to B an octave down") && said.contains("6 dB down"), said);
        said = fromTabMenu(o, "Other layer: octave up");
        expect(said.startsWith("Copied A to B an octave up"), said);
        bool heard = false;
        for (const auto& line : board.announcer().recent(12))
            heard = heard || line.contains("Doubled A onto B");
        expect(heard, "said: " + board.announcer().recent(12).joinIntoString(" | "));
        // the words picture: the hint line after Double
        (void) fromTabMenu(o, "Double");
        expect(picture(board, *o.panel, onBoard(board, board.hintLine()), "layer-notice"));
        o.editor.reset();
    }

    LAST_POLISH_APART void effectsHeld()
    {
        beginTest("No effect card moves or changes size under the resting pointer; the row fits itself again when it leaves; the player's own press at its let-go (D391)");
        const juce::ScopedJuceInitialiser_GUI gui;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& synth = *o.synth;
        auto& board = o.panel->board();
        auto& map = board.map();
        auto& view = synth.getViewState();
        auto& model = synth.getInterfaceModel();
        // 0.12.0 (WP38, Q7 B): the master's effects have a lane of their own, where six or even three are all very narrow
        // whatever was touched, so the scenario is in the layer's lane (was twelve effects in one shared lane): six
        // effects, the five touched last open with a knob each (Reverb among them), the one touched longest ago, Stutter,
        // very narrow (6 x 152 + 40 is 952 in its 870; 5 x 152 + 58 + 40, 858); the master's slots empty
        const std::vector<std::pair<const char*, const char*>> six { { "I1", "Drive" }, { "I2", "Reverb" }, { "I3", "EQ" }, { "I4", "Flanger" }, { "I5", "Chorus" },
                                                                      { "I6", "Stutter" } };
        for (int i = 0; i < 12; ++i)
        {
            auto* choice = dynamic_cast<juce::AudioParameterChoice*>(synth.getValueTreeState().getParameter(model.slotsOf(3, 0)[static_cast<std::size_t>(i)].typeId));
            model.setSlotType(0, 3, i, choice == nullptr || i >= 6 ? 0 : juce::jmax(0, choice->choices.indexOf(six[static_cast<std::size_t>(i)].second)));
        }
        o.panel->frameNow();
        view.touchedCards.clear();
        for (const auto* c : { "I2", "I1", "I5", "I3", "I4", "I6" }) // newest first: Reverb, Drive, Chorus, EQ (fourth), Flanger, Stutter
            view.touchedCards.add("A." + juce::String(c));
        view.pinnedCards.clear();
        view.cardSizes.clear();
        board.rack().row(2).lookAgain();
        double now = 300.0;
        const auto frame = [&] { now += 1.0 / 60.0; board.frame(now); };
        frame();
        auto* reverb = map.find("card.A.I2");
        auto* stutter = map.find("card.A.I6");
        expect(reverb != nullptr && stutter != nullptr);
        if (reverb == nullptr || stutter == nullptr)
            return;
        const auto sizeOf = [&](const juce::String& card)
        {
            const auto said = lineOf(map, card);
            // WP29: an effect card is open (with its screen and its knobs) or very narrow; 0.12.0 (WP39): "normal" or
            // "folded by the lane" (the effects' rule folds it); 0.32.0 (D647): a size as laid out is kept, "folded"
            for (const auto* word : { "folded by the lane", "folded", "normal" })
                if (said.contains(juce::String("(") + word))
                    return juce::String(word);
            return "none: " + said;
        };
        // 0.12.0 (WP38): the cards in the layer's lane (card.A.I2, I3, I6; were card.M.F2, F3, F6). 0.32.0 (D647): the row
        // laid out once as a load lays it out (Rack.cpp, effectsRow::loadLayout): every card at four knobs, the last
        // folding from the right while they do not fit; the touched order no longer chooses (it orders the step-down)
        expectEquals(sizeOf("card.A.I2"), juce::String("normal"), "Reverb normal");
        expectEquals(sizeOf("card.A.I1"), juce::String("normal"), "Drive, the first, normal");
        expectEquals(sizeOf("card.A.I6"), juce::String("folded"), "Stutter, the last, folded first");

        // the pointer rests on Reverb; the host moves Stutter's setting: touched, but nothing moves until the pointer leaves
        board.pointAtForTesting(reverb);
        frame();
        const auto reverbAt = reverb->getBounds(), stutterAt = stutter->getBounds();
        auto* p = synth.getValueTreeState().getParameter("pA.i6.p1"); // 0.12.0 (WP38): the layer's Stutter (was f6.p1)
        p->setValueNotifyingHost(p->getValue() < 0.5f ? 0.8f : 0.2f);
        frame();
        frame();
        expectEquals(view.touchedCards[0], juce::String("A.I6"), "Stutter touched");
        expect(reverb->getBounds() == reverbAt && stutter->getBounds() == stutterAt,
               "nothing moved under the pointer: Reverb " + reverb->getBounds().toString() + " was " + reverbAt.toString());
        expectEquals(sizeOf("card.A.I2"), juce::String("normal"), "Reverb still normal under the pointer");
        expectEquals(sizeOf("card.A.I6"), juce::String("folded"), "Stutter, touched, still folded under the pointer");
        // a structure change while the pointer rests (a type changed by the host on another card): still held
        model.setSlotType(0, 3, 3, typeIndexOf(synth, model.slotsOf(3, 0)[3].typeId, "Phaser"));
        frame();
        expectEquals(sizeOf("card.A.I2"), juce::String("normal"), "Reverb still normal after a type changed elsewhere");
        expect(reverb->getBounds() == reverbAt, "Reverb in its place");
        // a pointer on the sources row is off the effects row. 0.32.0 (D647): after the load only the player's clicks
        // change a card, so touches from outside (the host's Stutter, the type changed on I4) open nothing when it
        // leaves either (0.12.0 to 0.31.0: the row fitted itself again, the cards touched last opening)
        juce::StringArray sizesHeld;
        for (const auto* c : { "I1", "I2", "I3", "I4", "I5", "I6" })
            sizesHeld.add(sizeOf("card.A." + juce::String(c)));
        board.pointAtForTesting(map.find("card.A.G1"));
        frame();
        for (int i = 0; i < 6; ++i)
            expectEquals(sizeOf("card.A.I" + juce::String(i + 1)), sizesHeld[i], "the pointer gone: card.A.I" + juce::String(i + 1) + " as it was");

        // the player's own press on a card (D391) is a touch: its size kept; the player's click on its Open opens it at
        // the let-go, the pointer still on the row (0.32.0: a press alone opened it before)
        board.pointAtForTesting(map.find("card.A.I3"));
        frame();
        const auto eqBefore = sizeOf("card.A.I3");
        board.rack().touchCard(board.rack().viewOf(2, 2)); // I3 EQ pressed, the button already up in a test (0.12.0, WP38: was F3, 8)
        frame();
        expectEquals(sizeOf("card.A.I3"), eqBefore, "EQ, pressed: its size kept");
        if (eqBefore == "folded")
        {
            expect(o.panel->clickForMcp("card.A.I3.open").startsWith("Clicked"), "EQ's Open");
            frame();
        }
        expectEquals(sizeOf("card.A.I3"), juce::String("normal"), "EQ, opened by the player, normal at the let-go");
        board.pointAtForTesting(nullptr);
        frame();
        view.touchedCards.clear();
        view.cardSizes.clear();
        o.editor.reset();
    }

    /** A font's width of `text` at `size` (the knob name's face and tracking, or the number's). */
    static float nameWidth(const juce::String& text, float size, float tracking) { return kit::shapedWidth(kit::cssFont(kit::Face::label, size, tracking), text); } // Knob::nameFont's face (0.25.0: was the bold, which no name is drawn in)
    static float numberWidth(const juce::String& text, float size) { return kit::shapedWidth(kit::cssFont(kit::Face::mono, size), text); }

    LAST_POLISH_APART void lettering()
    {
        beginTest("Knob names and values: their size on a 1080p screen measured; every card's names and values at each size tried; the raise the cards hold");
        const juce::ScopedJuceInitialiser_GUI gui;
        namespace mk = coolsynth::panel::mainKnobs;
        auto o = openOnLayerA();
        expect(o.panel != nullptr);
        if (o.panel == nullptr)
            return;
        auto& synth = *o.synth;
        auto& model = synth.getInterfaceModel();
        auto& state = synth.getValueTreeState();

        // the window on a 1080p screen: the work area is the screen less the taskbar (48 at 100 %, 48 logical at 125 % and
        // 150 %); the editor is never taller than the work area (PanelEditor::fitToDesign), so the board's scale is the
        // work area over the design height, in device pixels the same at every Windows scale
        const int lidOpen = o.panel->designHeight();
        for (const float windowsScale : { 1.0f, 1.25f, 1.5f })
        {
            const float workArea = 1080.0f / windowsScale - 48.0f;
            const float scale = juce::jmin(1.0f, workArea / static_cast<float>(lidOpen));
            logMessage("1080p at " + juce::String(windowsScale * 100.0f, 0) + " %: the work area " + juce::String(workArea, 0) + " of " + juce::String(lidOpen)
                       + ", the board at " + juce::String(scale, 3) + "; a 9 px name " + juce::String(9.0f * scale * windowsScale, 2) + " device pixels, a 10 px value "
                       + juce::String(10.0f * scale * windowsScale, 2) + "; now " + juce::String(Knob::nameSize * scale * windowsScale, 2) + " and "
                       + juce::String(Knob::numberSize * scale * windowsScale, 2));
        }

        // every card's knob names, as Rack.cpp places them (0.25.0, D604; was main four 52 apart from 105 and the rest
        // in rows of four 51.33 apart, before WP34 and WP36): the card's four knobs' middles at 104.75 + 54k, the little
        // screen's right edge at 60 (8 + 52), the plate 80 + 54 x 4; the unfolded card every setting, the four first, in
        // rows of at most 13 (0.25.0; 14 before), the rows balanced (openedShapeOf), at the same places, its plate 80 + 54 across; each name
        // as Rack letters it (its short name where it has one, Rack::cardLettering) centred under its knob; it meets its
        // neighbour when it comes within 1.95 of it, of the screen (the first row) or of the plate's edge
        constexpr float firstMiddle = 104.75f, step = 54.0f, screenRight = 60.0f, plateLeft = 9.0f, clear = 1.95f;
        // the sizes tried, each with its letter spacing (em): the drawing's 9 at 0.03 first, the size chosen last, where
        // a name past the 54 pitch less 2 is drawn in the lettering before (Rack::knobNameFont)
        const std::vector<std::pair<float, float>> tries { { 9.0f, 0.03f }, { 9.25f, 0.03f }, { 9.5f, 0.03f }, { 10.0f, 0.03f }, { 10.5f, 0.03f },
                                                           { 9.25f, 0.015f }, { 9.25f, 0.0f }, { 9.5f, 0.0f }, { 9.75f, 0.0f }, { 10.0f, 0.0f },
                                                           { Knob::nameSize, Knob::nameTracking } };
        const int chosen = static_cast<int>(tries.size()) - 1;
        std::map<int, juce::StringArray> mainMeets, restMeets;
        juce::StringArray fallbacks; // the names drawn in the lettering before at the size chosen
        const auto letteredOf = [](const mk::Setting& s)
        {
            if (s.lettered.isNotEmpty())
                return s.lettered;
            const auto cut = coolsynth::panel::Rack::cardLettering(s.name);
            return cut.isNotEmpty() ? cut : s.name;
        };
        const auto look = [&](const juce::String& type, const mk::Settings& settings)
        {
            std::vector<mk::Setting> all(settings.main.begin(), settings.main.end());
            all.insert(all.end(), settings.rest.begin(), settings.rest.end());
            for (int t = 0; t < static_cast<int>(tries.size()); ++t)
            {
                const auto [size, tracking] = tries[static_cast<std::size_t>(t)];
                const auto widthOf = [&, size = size, tracking = tracking](const mk::Setting& s)
                {
                    const auto text = letteredOf(s);
                    return t == chosen ? kit::shapedWidth(coolsynth::panel::Rack::knobNameFont(text), text) : nameWidth(text, size, tracking);
                };
                const auto row = [&](const std::vector<mk::Setting>& knobs, int across, bool main)
                {
                    for (std::size_t i = 0; i < knobs.size(); ++i)
                    {
                        const auto& s = knobs[i];
                        if (s.id.isEmpty())
                            continue;
                        if (t == chosen && kit::shapedWidth(Knob::nameFont(), letteredOf(s)) > coolsynth::panel::Rack::knobNameRoom)
                            fallbacks.addIfNotAlreadyThere(type + " " + letteredOf(s));
                        const int place = static_cast<int>(i) % across, rowIndex = static_cast<int>(i) / across;
                        const float middle = firstMiddle + step * static_cast<float>(place);
                        float left = (rowIndex == 0 ? screenRight : plateLeft) + clear, right = 80.0f + step * static_cast<float>(across) - clear;
                        if (place > 0 && knobs[i - 1].id.isNotEmpty())
                            left = middle - step + 0.5f * widthOf(knobs[i - 1]) + clear;
                        if (place < across - 1 && i + 1 < knobs.size() && knobs[i + 1].id.isNotEmpty())
                            right = middle + step - 0.5f * widthOf(knobs[i + 1]) - clear;
                        if (widthOf(s) > 2.0f * juce::jmin(middle - left, right - middle))
                            (main ? mainMeets : restMeets)[t].addIfNotAlreadyThere(type + " " + letteredOf(s));
                    }
                };
                row(std::vector<mk::Setting>(settings.main.begin(), settings.main.end()), 4, true);
                // the unfolded card (Rack.cpp's openedShapeOf: rows of at most 13 since 0.25.0, D604, what the left lane's
                // 840 holds; WP36's 14 before; balanced, at least the card's 4 across)
                const int count = juce::jmax(1, static_cast<int>(all.size()));
                const int rows = (count + 12) / 13;
                row(all, juce::jmax(4, (count + rows - 1) / rows), false);
            }
        };
        const std::array<std::pair<int, mk::Kind>, 3> places { std::pair { 0, mk::Kind::source }, std::pair { 1, mk::Kind::filter }, std::pair { 3, mk::Kind::effect } };
        for (const auto& [section, kind] : places)
        {
            const auto slot = model.slotsOf(section, 0)[1];
            auto* type = dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(slot.typeId));
            for (int t = 1; type != nullptr && t < type->choices.size(); ++t)
            {
                model.setSlotType(0, section, 1, t);
                look(type->choices[t], mk::settingsOf(state, kind, slot.typeId.upToLastOccurrenceOf(".", false, false), type->choices[t]));
            }
            model.setSlotType(0, section, 1, 0);
        }
        look("Amp", mk::ampSettings(0));
        look("Notes", mk::notesSettings(0)); // 0.29.0: no own arp
        for (int t = 0; t < static_cast<int>(tries.size()); ++t)
        {
            juce::StringArray added; // the unfolded names that meet at this size and not at the drawing's
            for (const auto& n : restMeets[t])
                if (! restMeets[0].contains(n))
                    added.add(n);
            logMessage("names at " + juce::String(tries[static_cast<std::size_t>(t)].first, 2) + " px, spacing " + juce::String(tries[static_cast<std::size_t>(t)].second, 3)
                       + (t == chosen ? " em (chosen): " : " em: ") + juce::String(mainMeets[t].size()) + " main names meet a neighbour (" + mainMeets[t].joinIntoString(", ")
                       + "); " + juce::String(restMeets[t].size()) + " unfolded, " + juce::String(added.size()) + " more than at 9 (" + added.joinIntoString(", ") + ")");
        }
        // 0.25.0 (D604): the names past the 54 pitch less 2 at Inter 10, drawn at 9.5 and -0.02 em (a question for the owner)
        logMessage("names drawn in the lettering before (9.5 px, -0.02 em): " + juce::String(fallbacks.size()) + " (" + fallbacks.joinIntoString(", ") + ")");

        // every value of every slot type on the card knob's number line, at each size tried
        float line = 56.0f;
        if (auto* k = dynamic_cast<Knob*>(o.panel->board().map().find("card.A.P2.knob.1")))
            line = k->numberArea().getWidth();
        const std::set<float> numberSizes { 10.0f, 10.25f, 10.5f, 11.0f, Knob::numberSize }; // each once, counted once
        std::map<float, int> overLine;
        std::map<float, juce::String> widest, widestIn;
        std::map<float, float> widestWidth, widestInWidth; // widestIn: the widest within the line
        int values = 0;
        {
            auto measure = std::make_unique<SynthAudioProcessor>();
            juce::StringArray tables;
            for (auto* param : measure->getParameters())
            {
                auto* type = dynamic_cast<juce::AudioParameterChoice*>(param);
                if (type == nullptr || ! type->getParameterID().endsWith(".type"))
                    continue;
                const auto prefix = type->getParameterID().upToLastOccurrenceOf(".", false, false);
                if (dynamic_cast<coolsynth::parameters::v3::GenericSlotParameter*>(measure->getValueTreeState().getParameter(prefix + ".p1")) == nullptr)
                    continue;
                const auto key = type->choices.joinIntoString(",");
                if (tables.contains(key))
                    continue;
                tables.add(key);
                for (int t = 0; t < type->choices.size(); ++t)
                {
                    type->setValueNotifyingHost(type->convertTo0to1(static_cast<float>(t)));
                    for (int i = 1; i <= 12; ++i)
                        if (auto* g = dynamic_cast<coolsynth::parameters::v3::GenericSlotParameter*>(measure->getValueTreeState().getParameter(prefix + ".p" + juce::String(i)));
                            g != nullptr && g->isUsedByCurrentType() && g->currentDescriptor().params[static_cast<std::size_t>(i - 1)].unit != coolsynth::synth::v3::Unit::choice)
                            for (int s = 0; s <= 40; ++s)
                            {
                                const auto text = g->getText(static_cast<float>(s) / 40.0f, 1024);
                                ++values;
                                for (const float size : numberSizes)
                                {
                                    const float w = numberWidth(text, size);
                                    if (w > line)
                                        ++overLine[size];
                                    else if (numberWidth(text, 10.0f) <= line && w > widestInWidth[size])
                                    {
                                        widestInWidth[size] = w;
                                        widestIn[size] = text;
                                    }
                                    if (w > widestWidth[size])
                                    {
                                        widestWidth[size] = w;
                                        widest[size] = type->choices[t] + " " + g->getName(64) + " \"" + text + "\"";
                                    }
                                }
                            }
                }
            }
        }
        for (const float size : numberSizes)
            logMessage("values at " + juce::String(size, 1) + " px on the " + juce::String(line, 1) + " line: " + juce::String(overLine[size]) + " of " + juce::String(values)
                       + " (lists left out, a card letters them by name) wider; the widest " + juce::String(widestWidth[size], 1) + ", " + widest[size]
                       + "; the widest within it \"" + widestIn[size] + "\" " + juce::String(widestInWidth[size], 2) + ", "
                       + juce::String(0.5f * (line - widestInWidth[size]), 2) + " clear of each end (the first knob's: the screen's edge)");

        // the raise held: no main name meets a neighbour at the sizes chosen, no more unfolded names than at 9 px, no
        // number past its line that fitted at 10 px
        expectGreaterThan(Knob::nameSize, 9.0f, "the names raised");
        // the numbers stay: the widest within the line clear of the screen's edge by at least the pixel it had at 10 px
        expectEquals(Knob::numberSize, 10.0f, "the values as drawn");
        expect(0.5f * (line - widestInWidth[Knob::numberSize]) >= 0.5f * (line - widestInWidth[10.0f]) - 0.01f, "no value nearer the screen than at 10 px");
        expect(mainMeets[chosen].isEmpty(), "a main name meets its neighbour: " + mainMeets[chosen].joinIntoString(", "));
        for (const auto& n : restMeets[chosen])
            expect(restMeets[0].contains(n), "an unfolded name that met none at 9 px meets one: " + n);
        expect(overLine[Knob::numberSize] <= overLine[10.0f], "no value past its line that fitted before");
        synth.setCurrentProgram(presetNamed("Supersaw"));
        o.panel->frameNow();
        auto& board = o.panel->board();
        if (auto* card = board.map().find("card.A.P2"))
            expect(picture(board, *o.panel, onBoard(board, *card).expanded(8), "knob-lettering"));
        o.editor.reset();
    }

    LAST_POLISH_APART void sampleByName()
    {
        beginTest("A Sample slot's instrument by name: 0.9.0's fraction loads to the same instrument; one added in the list's middle shifts nothing saved");
        const juce::ScopedJuceInitialiser_GUI gui;
        // the frozen list is 0.9.0's: every name in it is in the list of now
        const auto now = keys::listNow();
        for (const auto& nameText : keys::listOf090())
            expect(now.contains(nameText), nameText + " in the list of now");
        expectEquals(keys::listOf090().size(), 45, "0.9.0's 45");

        // 0.9.0's own project, Kalimba in A's G1 at the fraction 18/44
        const auto file = juce::File(COOLSYNTH_SOURCE_DIR).getChildFile("tests/data/loading-0.9.0/kalimba-conservatory.xml");
        const auto xml = juce::parseXML(file);
        expect(xml != nullptr, file.getFullPathName());
        if (xml == nullptr)
            return;
        const auto sampleOf = [](SynthAudioProcessor& synth, const juce::String& prefix) { return keys::nameAt(synth.getValueTreeState().getParameter(prefix + ".p1")->getValue()); };
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            restore(*synth, blockOf(*xml));
            expectEquals(sampleOf(*synth, "pA.g1"), juce::String("Kalimba"), "0.9.0's project: Kalimba");
        }
        keys::useListForTesting(listWithOneInTheMiddle());
        {
            auto synth = std::make_unique<SynthAudioProcessor>();
            restore(*synth, blockOf(*xml));
            expectEquals(sampleOf(*synth, "pA.g1"), juce::String("Kalimba"), "0.9.0's project with an instrument added in the middle: still Kalimba");
        }
        keys::useListForTesting(std::nullopt);

        // a project and a sound saved now: the name beside the fraction; loaded where an instrument was added in the middle
        auto source = std::make_unique<SynthAudioProcessor>();
        source->setCurrentProgram(juce::jmax(0, presetNamed("Supersaw")));
        auto& model = source->getInterfaceModel();
        model.setSlotType(1, 0, 1, typeIndexOf(*source, "pB.g2.type", "Sample"));
        model.setSlotType(0, 0, 0, typeIndexOf(*source, "pA.g1.type", "Sample"));
        source->getValueTreeState().getParameter("pA.g1.p1")->setValueNotifyingHost(keys::fractionOf("Cellos").value_or(0.0f));
        source->getValueTreeState().getParameter("pB.g2.p1")->setValueNotifyingHost(keys::fractionOf("Timpani").value_or(0.0f));
        expectEquals(sampleOf(*source, "pA.g1"), juce::String("Cellos"));
        expectEquals(source->getValueTreeState().getParameter("pA.g1.p1")->getCurrentValueAsText(), juce::String("Cellos"), "the host's text the same");
        juce::MemoryBlock project;
        source->getStateInformation(project);
        const auto projectXml = juce::AudioProcessor::getXmlFromBinary(project.getData(), static_cast<int>(project.getSize()));
        expect(projectXml != nullptr && projectXml->toString().contains("<SAMPLES") && projectXml->toString().contains("pA_g1=\"Cellos\"")
                   && projectXml->toString().contains("pB_g2=\"Timpani\""), "the project names them");
        const auto soundXml = source->createParameterStateXml();
        expect(soundXml != nullptr && soundXml->getChildByName(keys::tag) != nullptr && soundXml->getChildByName(keys::tag)->getStringAttribute("pA_g1") == "Cellos",
               "a saved sound names it");
        keys::useListForTesting(listWithOneInTheMiddle());
        {
            auto target = std::make_unique<SynthAudioProcessor>();
            restore(*target, project);
            expectEquals(sampleOf(*target, "pA.g1"), juce::String("Cellos"), "the project: Cellos");
            expectEquals(sampleOf(*target, "pB.g2"), juce::String("Timpani"), "and Timpani");
            auto other = std::make_unique<SynthAudioProcessor>();
            expect(other->applyParameterStateXml(*soundXml, false), "the sound applies");
            expectEquals(sampleOf(*other, "pA.g1"), juce::String("Cellos"), "the saved sound: Cellos");
        }
        keys::useListForTesting(std::nullopt);
        // the host's automation: the parameter as it was, a value the host sets plays what its text says
        auto* p = source->getValueTreeState().getParameter("pA.g1.p1");
        for (const auto* nameText : { "Glass", "Kalimba", "Timpani" })
        {
            p->setValueNotifyingHost(keys::fractionOf(nameText).value_or(0.0f));
            expectEquals(p->getCurrentValueAsText(), juce::String(nameText), "the host sets it by value");
        }
    }

    void runTest() override
    {
        normalize();
        layerNotices();
        effectsHeld();
        lettering();
        sampleByName();
    }
};

static EditingLastPolishTests editingLastPolishTests;
