// Package 12 (WP12, D451) bundle 3: names, roles, states and regions for screen readers. Group "Panel: names for
// screen readers". No window: the AccessTree reads every handler as JUCE's getChildren gives them to UI Automation and
// VoiceOver; the KeyRouter sends Tab, F6 and Ctrl+Tab as the window does. The processor and the editor on the heap.

#include <memory>
#include <set>

#include <juce_gui_basics/juce_gui_basics.h>

#include "interface/ViewState.h"
#include "midi/ControllerSetup.h"
#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/AccessTree.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/KeyRouter.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/PlayStrip.h"
#include "presets/FactoryPresets.h"

#if JUCE_MSVC
 #define ACCESS_TEST_APART __declspec(noinline)
#else
 #define ACCESS_TEST_APART
#endif

namespace
{
    namespace focus = coolsynth::panel::focus;
    using coolsynth::panel::AccessTree;
    using coolsynth::panel::KeyRouter;
    using Role = juce::AccessibilityRole;

    int presetNumber(const juce::String& name)
    {
        for (int i = 0; i < coolsynth::presets::getFactoryPresetCount(); ++i)
            if (coolsynth::presets::getFactoryPreset(i).name == name)
                return i;
        return -1;
    }

    /** A glyph for a name: no letter or digit in it ("×", "▶", "›"). */
    bool isGlyph(const juce::String& name)
    {
        for (auto c : name)
            if (juce::CharacterFunctions::isLetterOrDigit(c))
                return false;
        return true;
    }

    /** What the paper's rules find wrong with an element, or nothing. */
    juce::String fault(const AccessTree::Element& e)
    {
        if (e.role == Role::unspecified)
            return "role unspecified";
        if (e.name.trim().isEmpty() && ! (e.role == Role::staticText || e.role == Role::image || e.role == Role::ignored))
            return "no name";
        if (e.name.isNotEmpty() && isGlyph(e.name))
            return "a glyph for a name";
        if (e.role == Role::slider && (! e.hasRange || e.value.isEmpty()))
            return "a slider without a range or a text";
        return {};
    }
}

class PanelAccessTests final : public juce::UnitTest
{
public:
    PanelAccessTests() : juce::UnitTest("Panel: names for screen readers", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        beginTest("A panel on Supersaw");
        coolsynth::midi::ControllerSetup::instance().useForTesting({});
        auto synth = std::make_unique<SynthAudioProcessor>();
        synth->setCurrentProgram(presetNumber("Supersaw"));
        std::unique_ptr<juce::AudioProcessorEditor> editor(synth->createEditorAndMakeActive());
        auto* panel = dynamic_cast<PanelEditor*>(editor.get());
        expect(panel != nullptr);
        if (panel == nullptr)
            return;
        auto& view = synth->getViewState();
        // 0.25.0 (D604): the closed lid's face is now the Editor view hidden with Play shown (the Arp, Chord and Voices
        // lanes under the pinned row)
        view.lidOpen = false;
        view.playOpen = true;
        view.macrosOpen = true;
        view.keysFolded = false;
        panel->board().viewChanged();
        panel->frameNow();

        faces(*synth, *panel);
        regionsAndTab(*synth, *panel);
        states(*synth, *panel);
        afterLoss(*synth, *panel);

        focus::moveTo(*panel, focus::How::mouse);
        editor = nullptr;
        synth = nullptr;
    }

private:
    /** Every element of the face shown judged by the paper's rules; the faults logged, none expected. */
    void judge(PanelEditor& panel, const juce::String& face)
    {
        panel.frameNow();
        const AccessTree tree(panel);
        juce::StringArray faults;
        for (const auto& e : tree.elements())
            if (const auto f = fault(e); f.isNotEmpty())
            {
                const auto known = panel.board().map().nameOf(*e.component);
                faults.add(f + ": " + (known.isNotEmpty() ? known : juce::String(typeid(*e.component).name())) + " | " + AccessTree::line(e).trim());
            }
        logMessage(face + ": " + juce::String(static_cast<int>(tree.elements().size())) + " elements, " + juce::String(faults.size()) + " faults");
        for (const auto& f : faults)
            logMessage("  " + f);
        expect(faults.isEmpty(), face + ": " + juce::String(faults.size()) + " elements break the rules (logged)");
    }

    ACCESS_TEST_APART void faces(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        beginTest("Every face: no role unspecified, no unnamed element but empty text, no glyph for a name, every slider with a range and a text");
        auto& board = panel.board();
        judge(panel, "Editor hidden, Play shown");
        // 0.25.0 (D604): the sound list is a popup under the sound's name, judged open
        board.openBrowser();
        expect(board.soundListOpen(), "the sound list's popup open");
        judge(panel, "the sound list's popup open");
        expect(board.closeSoundList(), "and closed again");
        board.toggleLid();
        board.showTab(0);
        judge(panel, "layer A");
        // bundle 4: an open menu, a popup menu of menu items
        if (auto* knob = board.map().find("card.A.P2.knob.1"))
        {
            KeyRouter keys(panel, [&panel] { return panel.pressMenuKey(); });
            focus::moveTo(*knob, focus::How::keys);
            (void) keys.press("Shift+F10");
            expect(board.menu().showing(), "the knob's menu open");
            judge(panel, "a knob's menu open");
            (void) keys.press("Escape");
        }
        board.showTab(2);
        synth.getViewState().matrixAsGrid = false; // WP16: the grid shows first; the list judged first as before
        board.viewChanged();
        judge(panel, "the Matrix as a list");
        synth.getViewState().matrixAsGrid = true;
        board.viewChanged();
        judge(panel, "the Matrix as a grid");
        synth.getViewState().matrixAsGrid = false;
        board.viewChanged();
        board.showTab(1);
        judge(panel, "layer B");
        board.toggleLid();
        panel.frameNow();
    }

    ACCESS_TEST_APART void regionsAndTab(SynthAudioProcessor&, PanelEditor& panel)
    {
        beginTest("The regions named in order; Tab walks every control once and Shift+Tab back; F6 visits the regions and wraps");
        auto& board = panel.board();
        const auto regions = board.regions();
        juce::StringArray names;
        for (const auto& r : regions)
            names.add(r.name);
        logMessage("regions, Editor hidden, Play shown: " + names.joinIntoString(", "));
        // 0.25.0 (D604, Board::regions): top to bottom; the sound list only while its popup is open
        // 0.25.0: check on the first run
        // 0.33.0 (D651): the navigation row went into the top bar, its "Tabs" region with it
        // 0.34.0 (D665): with two layers the Play view's Layer lane a region after the Chord
        const juce::String wanted = board.playStrip().twoLayerForm() ? "Top bar, Picture, Global, Pinned, Arp, Chord, Layer, Keys"
                                                                     : "Top bar, Picture, Global, Pinned, Arp, Chord, Keys";
        expect(names.joinIntoString(", ") == wanted, names.joinIntoString(", "));
        // Tab: every control once, in the regions' order, round to the first
        std::vector<juce::Component*> order;
        for (const auto& r : regions)
            order.insert(order.end(), r.controls.begin(), r.controls.end());
        KeyRouter keys(panel, [] { return false; });
        focus::moveTo(panel, focus::How::mouse);
        std::set<juce::Component*> seen;
        bool inOrder = true;
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            (void) keys.press("Tab");
            inOrder = inOrder && focus::current() == order[i];
            seen.insert(focus::current());
        }
        expect(inOrder && seen.size() == order.size(), "Tab walks " + juce::String(static_cast<int>(order.size())) + " controls in order, each once");
        (void) keys.press("Tab");
        expect(focus::current() == order.front(), "and round to the first");
        (void) keys.press("Shift+Tab");
        expect(focus::current() == order.back(), "Shift+Tab back to the last");
        // F6
        focus::moveTo(*order.front(), focus::How::keys);
        bool regionsInOrder = true;
        for (std::size_t r = 1; r <= regions.size(); ++r)
        {
            (void) keys.press("F6");
            regionsInOrder = regionsInOrder && focus::current() == regions[r % regions.size()].controls.front();
        }
        expect(regionsInOrder, "F6 visits every region's first control and wraps");
        // every clickable part the map holds in view is reached by Tab
        juce::StringArray missed;
        for (const auto& e : board.map().all())
            if (e.component != nullptr && e.component->getWantsKeyboardFocus() && focus::shownWithin(e.component, &board) && e.component->isEnabled()
                && seen.count(e.component) == 0)
                missed.add(e.name);
        expect(missed.isEmpty(), "the map's controls that take the keys, not reached by Tab: " + missed.joinIntoString(", "));
    }

    ACCESS_TEST_APART void states(SynthAudioProcessor& synth, PanelEditor& panel)
    {
        beginTest("Ctrl+Tab steps the tabs; a radio group's choice, a switch's checked state, a fold's expanded state follow the model");
        auto& board = panel.board();
        auto& view = synth.getViewState();
        KeyRouter keys(panel, [] { return false; });
        board.toggleLid();
        board.showTab(0);
        panel.frameNow();
        focus::moveTo(panel, focus::How::mouse);
        (void) keys.press("Ctrl+Tab");
        panel.frameNow();
        expectEquals(view.tab, 1, "Ctrl+Tab: the next tab");
        (void) keys.press("Ctrl+Shift+Tab");
        panel.frameNow();
        expectEquals(view.tab, 0, "Ctrl+Shift+Tab: back");
        const auto element = [&](const juce::String& nameText)
        {
            auto* c = board.map().find(nameText);
            return c != nullptr ? AccessTree::elementOf(*c) : AccessTree::Element {};
        };
        const auto tab = element("tab.layerA");
        expect(tab.role == Role::radioButton && tab.state.isChecked() && ! tab.state.isCheckable(), "the shown tab: a radio button, checked, not checkable: " + AccessTree::line(tab));
        expect(! element("tab.layerB").state.isChecked(), "the other tab not checked");
        // 0.25.0 (D604): the lid's fold became the view switch's Editor (its old name "lid" kept), a switch checked while shown
        const auto lid = element("view.editor");
        // 0.32.0 (D647): Play and Editor one pair of radio buttons, exactly one on
        expect(lid.role == Role::radioButton && lid.state.isChecked(), "the Editor view's switch: a radio button, checked while shown: " + AccessTree::line(lid));
        expect(element("view.play").role == Role::radioButton && ! element("view.play").state.isChecked(), "Play its pair, not checked: " + AccessTree::line(element("view.play")));
        board.toggleLid();
        panel.frameNow();
        expect(! element("view.editor").state.isChecked(), "and not checked while hidden: " + AccessTree::line(element("view.editor")));
        const auto arp = element("arp.on");
        expect(arp.role == Role::toggleButton && arp.state.isCheckable(), "the arp's switch: a toggle button, checkable: " + AccessTree::line(arp));
        const auto previous = element("sound.previous");
        expectEquals(previous.name, juce::String("Previous sound"));
        expectEquals(element("sound.next").name, juce::String("Next sound"));
    }

    /** WP12 nearestAfterLoss: a focused card knob whose card folds (WP39: its smaller arrow; compact went) hands the focus
        to the control now in its place in its row, not to nothing. */
    ACCESS_TEST_APART void afterLoss(SynthAudioProcessor&, PanelEditor& panel)
    {
        beginTest("A focused card knob whose card folds hands the focus to its row's next control");
        auto& board = panel.board();
        board.toggleLid();
        board.showTab(0);
        panel.frameNow();
        auto* knob = board.map().find("card.A.P1.knob.1");
        expect(knob != nullptr && focus::shownWithin(knob, &board), "card.A.P1.knob.1 in view");
        if (knob == nullptr)
            return;
        const auto regionOf = [&](juce::Component* c)
        {
            for (const auto& r : board.regions())
                if (focus::stopOf(r.controls, c) >= 0)
                    return r.name;
            return juce::String();
        };
        const auto row = regionOf(knob);
        focus::moveTo(*knob, focus::How::keys);
        panel.frameNow();
        const juce::Component::SafePointer<juce::Component> was(knob);
        (void) panel.clickForMcp("card.A.P1.shrink"); // WP39: folded, its knobs gone
        panel.frameNow();
        auto* now = focus::current();
        const bool shown = now != nullptr && focus::shownWithin(now, &board) && now->getWantsKeyboardFocus();
        expect(shown && now != was.getComponent(), "the focus on a shown control after the knob went: " + (now != nullptr ? board.map().nameOf(*now) : juce::String("none")));
        expect(row.isNotEmpty(), "the knob's row is a region");
        expectEquals(regionOf(now), row, "in the knob's row");
        (void) panel.clickForMcp("card.A.P1.grow"); // back to normal (a folded card's bigger arrow unfolds it)
        board.toggleLid();
        panel.frameNow();
    }
};

static PanelAccessTests panelAccessTests;
