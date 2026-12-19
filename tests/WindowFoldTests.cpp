// D579 (0.18.3): the owner's finding, a second time. On the app at 175 % (a 3840 x 2160 screen), a card unfolded and
// folded again with the side arrows moved the whole window, and a thin dark line showed for a moment above the panel.
// The editor sits in a window built as JUCE's standalone builds its own (juce_StandaloneFilterWindow.h: a
// DocumentWindow with the decorator constrainer, the content that follows the editor's size and hands the editor its
// own), on the desktop but never shown, so the system's real pixel rounding is in play and nothing reaches the screen.
// Every change of the window, its content and the editor is recorded as it happens, and after each message, with the
// window's place in screen pixels and the board's top edge in screen pixels; none may change while a card folds.
// Processors and editors on the heap, each check in a member function of its own (MSVC Debug frames).

#include <cmath>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "plugin/PanelEditor.h"
#include "plugin/SynthAudioProcessor.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/UiMap.h"
#include "presets/FactoryPresets.h"

#include <functional>

#if JUCE_WINDOWS // the system's own pixel rounding at a fractional scale is Windows'; elsewhere the group says so and stops
namespace juce::detail
{
    bool dispatchNextMessageOnSystemQueue(bool returnIfNoPendingMessages); // juce_Messaging_windows.cpp
}
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>

namespace
{
namespace foldwin
{
    /** The window's area on the screen in the system's own pixels: the whole window and its client area. */
    struct Physical
    {
        juce::Rectangle<int> window, client;
        bool operator==(const Physical& o) const { return window == o.window && client == o.client; }
        bool operator!=(const Physical& o) const { return ! (*this == o); }
    };

    Physical physicalOf(juce::Component& window)
    {
        Physical p;
        auto* peer = window.getPeer();
        if (peer == nullptr)
            return p;
        auto* hwnd = static_cast<HWND>(peer->getNativeHandle());
        RECT r {};
        if (GetWindowRect(hwnd, &r))
            p.window = { r.left, r.top, r.right - r.left, r.bottom - r.top };
        RECT c {};
        POINT origin { 0, 0 };
        if (GetClientRect(hwnd, &c) && ClientToScreen(hwnd, &origin))
            p.client = { origin.x, origin.y, c.right - c.left, c.bottom - c.top };
        return p;
    }

    /** A window built as JUCE's standalone window builds its own (juce_StandaloneFilterWindow.h, JUCE 9.0.5): the same
        DocumentWindow, the same constrainer that asks the editor's, the same content that sizes itself to the editor and
        hands the editor its size; the notification strip and the Options button left out (CoolSynth hides Options). */
    class AppLikeWindow final : public juce::DocumentWindow
    {
    public:
        class Content final : public juce::Component, private juce::ComponentListener
        {
        public:
            Content(AppLikeWindow& w, juce::AudioProcessorEditor& e) : owner(w), editor(e)
            {
                editor.addComponentListener(this);
                handleMovedOrResized();
                addAndMakeVisible(editor);
            }
            ~Content() override
            {
                editor.removeComponentListener(this);
                removeChildComponent(&editor);
            }
            void resized() override { handleResized(); }
            juce::ComponentBoundsConstrainer* getEditorConstrainer() const { return editor.getConstrainer(); }
            juce::BorderSize<int> computeBorder() const
            {
                juce::BorderSize<int> native;
                if (auto* peer = owner.getPeer())
                    if (const auto frame = peer->getFrameSizeIfPresent())
                        native = *frame;
                return native.addedTo(owner.getContentComponentBorder());
            }

        private:
            void handleResized()
            {
                auto r = getLocalBounds();
                const auto newPos = r.getTopLeft().toFloat().transformedBy(editor.getTransform().inverted());
                if (preventResizingEditor)
                    editor.setTopLeftPosition(newPos.roundToInt());
                else
                    editor.setBoundsConstrained(editor.getLocalArea(this, r.toFloat()).withPosition(newPos).toNearestInt());
            }
            void handleMovedOrResized()
            {
                const juce::ScopedValueSetter<bool> scope(preventResizingEditor, true);
                const auto rect = getLocalArea(&editor, editor.getLocalBounds());
                setSize(rect.getWidth(), rect.getHeight());
            }
            void componentMovedOrResized(juce::Component&, bool, bool) override { handleMovedOrResized(); }

            AppLikeWindow& owner;
            juce::AudioProcessorEditor& editor;
            bool preventResizingEditor = false;
        };

        class DecoratorConstrainer final : public juce::BorderedComponentBoundsConstrainer
        {
        public:
            juce::ComponentBoundsConstrainer* getWrappedConstrainer() const override { return content != nullptr ? content->getEditorConstrainer() : nullptr; }
            juce::BorderSize<int> getAdditionalBorder() const override { return content != nullptr ? content->computeBorder() : juce::BorderSize<int>{}; }
            Content* content = nullptr;
        };

        /** The window as the app makes it, at `place` (its top-left on the screen; none: centred on the main screen, as a
            first start). On the desktop, never made visible. */
        AppLikeWindow(juce::AudioProcessorEditor& editor, juce::Colour ground, std::optional<juce::Point<int>> place)
            : juce::DocumentWindow("CoolSynth", ground, juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton, true)
        {
            setConstrainer(&decorator);
            setTitleBarButtonsRequired(juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton, false);
            auto* content = new Content(*this, editor);
            decorator.content = content;
            setContentOwned(content, true);
            const auto& displays = juce::Desktop::getInstance().getDisplays();
            juce::Rectangle<int> bounds { getWidth(), getHeight() };
            if (place.has_value())
            {
                const auto limits = displays.getDisplayForRect(bounds.withPosition(*place))->userBounds.toNearestInt();
                bounds.setPosition(juce::jlimit(limits.getX(), juce::jmax(limits.getX(), limits.getRight() - bounds.getWidth()), place->x),
                                   juce::jlimit(limits.getY(), juce::jmax(limits.getY(), limits.getBottom() - bounds.getHeight()), place->y));
            }
            else if (const auto* main = displays.getPrimaryDisplay())
            {
                const auto area = main->userBounds.toNearestInt();
                bounds.setPosition(area.getCentreX() - bounds.getWidth() / 2, area.getCentreY() - bounds.getHeight() / 2);
            }
            setBoundsConstrained(bounds);
            setResizable(editor.isResizable(), false);
        }

        ~AppLikeWindow() override
        {
            clearContentComponent();
        }

        void closeButtonPressed() override {}

        DecoratorConstrainer decorator;
    };

    /** One moment: what the window, the content, the editor and the board were, and in screen pixels where the window was
        and where the board's top edge and the title bar's foot fell. */
    struct Moment
    {
        juce::String what;
        Physical physical;
        juce::Rectangle<int> window, content, editor;
        juce::Rectangle<float> board; // in the window
        double boardTop = 0.0;        // the board's top edge on the screen, in screen pixels
        double titleFoot = 0.0;       // the title bar's foot on the screen, in screen pixels

        /** The screen rows between the title bar's foot and the board's top (the window's ground and the editor's show
            there): the dark line when it grows. */
        [[nodiscard]] double rowsAbove() const { return boardTop - titleFoot; }

        [[nodiscard]] juce::String said() const
        {
            return what + ": window " + window.toString() + ", on the screen " + physical.window.toString() + " (client " + physical.client.toString()
                   + "), content " + content.toString() + ", editor " + editor.toString() + ", board " + board.toString()
                   + ", board top at " + juce::String(boardTop, 3) + " px, title bar's foot at " + juce::String(titleFoot, 3) + " px";
        }
    };

    /** Listens to the window, the content and the editor; takes a moment at each change and when asked. */
    class Recorder final : private juce::ComponentListener
    {
    public:
        Recorder(AppLikeWindow& w, PanelEditor& e) : window(w), editor(e)
        {
            window.addComponentListener(this);
            if (auto* c = window.getContentComponent())
                c->addComponentListener(this);
            editor.addComponentListener(this);
        }
        ~Recorder() override
        {
            window.removeComponentListener(this);
            if (auto* c = window.getContentComponent())
                c->removeComponentListener(this);
            editor.removeComponentListener(this);
        }

        Moment take(const juce::String& what) const
        {
            Moment m;
            m.what = what;
            m.physical = physicalOf(window);
            m.window = window.getBounds();
            if (auto* c = window.getContentComponent())
                m.content = c->getBounds();
            m.editor = editor.getBounds();
            auto& board = editor.board();
            m.board = window.getLocalArea(&board, board.getLocalBounds().toFloat());
            const double scale = juce::Desktop::getInstance().getGlobalScaleFactor()
                                 * (window.getPeer() != nullptr ? window.getPeer()->getPlatformScaleFactor() : 1.0);
            m.boardTop = m.physical.client.getY() + m.board.getY() * scale;
            m.titleFoot = m.physical.client.getY() + window.getContentComponentBorder().getTop() * scale; // the border and the title bar
            return m;
        }

        std::vector<Moment> moments;
        bool recording = false;

    private:
        void componentMovedOrResized(juce::Component& c, bool moved, bool resized) override
        {
            if (! recording)
                return;
            const juce::String who = &c == &window ? "the window" : (&c == &editor ? "the editor" : "the content");
            moments.push_back(take(who + (moved ? " moved" : "") + (resized ? " resized" : "")));
        }

        AppLikeWindow& window;
        PanelEditor& editor;
    };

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
        std::unique_ptr<AppLikeWindow> window;
        std::unique_ptr<Recorder> recorder;

        ~Opened()
        {
            recorder = nullptr;
            window = nullptr; // the window lets the editor go before the editor goes
            editor = nullptr;
            synth = nullptr;
        }
    };

    /** The messages waiting run, one at a time (the window placed on the screen after a fit, keepOnScreen, comes this
        way); `each` is called after every one. How many ran. */
    int settle(const std::function<void()>& each = {})
    {
        int ran = 0;
        while (ran < 400 && juce::detail::dispatchNextMessageOnSystemQueue(true))
        {
            ++ran;
            if (each)
                each();
        }
        return ran;
    }

    /** Supersaw with an effect in A's first insert and the master's first place, the lid open on layer A, at the window
        size `percent`, in a window like the app's on this computer's own screen. */
    std::unique_ptr<Opened> open(int percent, std::optional<juce::Point<int>> place)
    {
        auto o = std::make_unique<Opened>();
        o->synth = std::make_unique<SynthAudioProcessor>();
        o->synth->setCurrentProgram(juce::jmax(0, soundNamed("Supersaw")));
        for (const auto* slot : { "pA.i1.type", "f1.type" })
            if (auto* t = dynamic_cast<juce::AudioParameterChoice*>(o->synth->getValueTreeState().getParameter(slot)); t != nullptr && t->getIndex() == 0)
                t->setValueNotifyingHost(t->convertTo0to1(static_cast<float>(juce::jmax(1, t->choices.indexOf("Chorus")))));
        auto& view = o->synth->getViewState();
        view.macrosOpen = true;
        view.lidOpen = true;
        view.showTab(0);
        view.cardSizes.clear();
        view.pinnedCards.clear();
        view.touchedCards.clear();
        o->synth->chooseWindowSize(percent);
        o->editor.reset(o->synth->createEditorAndMakeActive());
        o->panel = dynamic_cast<PanelEditor*>(o->editor.get());
        if (o->panel == nullptr)
            return o;
        coolsynth::panel::focus::forgetForTesting();
        o->panel->board().setSkin(1, true);
        o->panel->board().pointAtForTesting(nullptr);
        o->panel->frameNow();
        o->window = std::make_unique<AppLikeWindow>(*o->editor, o->panel->windowGround(), place);
        (void) settle(); // the first start: the window placed, refitted to the screen's room once its frame is known
        o->panel->frameNow();
        (void) settle();
        o->recorder = std::make_unique<Recorder>(*o->window, *o->panel);
        return o;
    }
} // namespace foldwin
} // namespace

class WindowFoldTests final : public juce::UnitTest
{
public:
    WindowFoldTests() : juce::UnitTest("Window (D579): a card folded and unfolded leaves the app's window and the board in place on the screen", "Interface") {}

    void runTest() override
    {
        const juce::ScopedJuceInitialiser_GUI gui;
        // D595: these checks drive a real window on this computer's own screen and need room for it. GitHub's
        // runner has a screen of 1024 x 768, where the window cannot fit at any scale tried; there the group says so
        // and checks nothing, instead of failing on the screen.
        if (const auto* main = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            const double workWidth = static_cast<double>(main->userBounds.getWidth()) * main->scale;
            const double workHeight = static_cast<double>(main->userBounds.getHeight()) * main->scale;
            if (workWidth < 1920.0 || workHeight < 1000.0)
            {
                beginTest("This screen is under 1920 x 1000 pixels: the window checks are not run here");
                logMessage("this computer's main screen: " + describeScreen() + "; too small for the window checks, none run");
                expect(true);
                return;
            }
        }
        const auto screenWas = PanelEditor::screenForEveryEditorForTesting;
        PanelEditor::screenForEveryEditorForTesting.reset(); // this computer's own screen, as the app has it
        PanelEditor::appForTesting = true;
        const float platform = platformScale();
        logMessage("this computer's main screen: " + describeScreen() + "; the system's scale " + juce::String(platform, 3));
        // 1.75 is the system's own (the owner's screen); the others are the system's scale times JUCE's global scale,
        // the same window code with one more rounding (the global scale's) in front of it
        for (const float scale : { 1.75f, 1.0f, 1.25f, 1.5f })
            for (const int percent : { 100, 125, 150 })
                atScale(scale, platform, percent);
        juce::Desktop::getInstance().setGlobalScaleFactor(1.0f);
        PanelEditor::appForTesting = false;
        PanelEditor::screenForEveryEditorForTesting = screenWas;
    }

private:
    static float platformScale()
    {
        juce::Component probe;
        probe.setSize(10, 10);
        probe.addToDesktop(0); // never shown
        const float s = probe.getPeer() != nullptr ? static_cast<float>(probe.getPeer()->getPlatformScaleFactor()) : 1.0f;
        probe.removeFromDesktop();
        return s;
    }

    static juce::String describeScreen()
    {
        const auto* main = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
        if (main == nullptr)
            return "none";
        return "logical " + main->logicalBounds.toString() + ", work area " + main->userBounds.toString() + ", scale " + juce::String(main->scale, 3)
               + ", dpi " + juce::String(main->dpi, 0);
    }

    void atScale(float scale, float platform, int percent)
    {
        const float global = scale / juce::jmax(0.01f, platform);
        juce::Desktop::getInstance().setGlobalScaleFactor(global);
        auto o = foldwin::open(percent, std::nullopt);
        const auto where = juce::String(scale, 2) + " (window size " + juce::String(percent) + " %)";
        beginTest("At " + where + ": the window and the board stay put while each kind of card folds and unfolds");
        if (o->panel == nullptr || o->window == nullptr)
        {
            expect(false, "the editor in its window");
            return;
        }
        logMessage(o->recorder->take("settled at " + where).said());
        placedAndCovered(*o, where);
        for (const auto* card : { "card.A.G1", "card.A.P1", "card.A.I1", "card.M.F1" })
            cardRound(*o, card, where);
        lidRound(*o, percent, where);
    }

    /** 0.22.0 (the lead's finding with 0.18.4, at 175 % and window size 125 %): with the lid opened and closed again the
        closed window came back at the open lid's fitted size, not the chosen one, and its width moved 2 px on each
        toggle. Closed, opened and closed twice: each closed window the same size, the chosen size kept. */
    void lidRound(foldwin::Opened& o, int percent, const juce::String& where)
    {
        auto& panel = *o.panel;
        const auto toggle = [&o, &panel]
        {
            (void) panel.clickForMcp("lid");
            panel.frameNow();
            (void) foldwin::settle();
            panel.frameNow();
            (void) foldwin::settle();
            return o.recorder->take("after the lid");
        };
        const auto closed = toggle();
        const auto open1 = toggle();
        const auto closedAgain = toggle();
        const auto open2 = toggle();
        const auto closedLast = toggle();
        logMessage("at " + where + ": the lid closed " + closed.physical.window.toString() + ", open " + open1.physical.window.toString() + ", closed "
                   + closedAgain.physical.window.toString() + ", open " + open2.physical.window.toString() + ", closed " + closedLast.physical.window.toString()
                   + "; the kept scale " + juce::String(o.synth->keptEditorScale(), 4) + " (chosen " + juce::String(percent) + " %)");
        expect(closed.physical.window.getWidth() == closedAgain.physical.window.getWidth() && closed.physical.window.getHeight() == closedAgain.physical.window.getHeight()
                   && closed.physical.window.getWidth() == closedLast.physical.window.getWidth(),
               "at " + where + ": the closed window the same size after each opening");
        expect(open1.physical.window.getWidth() == open2.physical.window.getWidth() && open1.physical.window.getHeight() == open2.physical.window.getHeight(),
               "at " + where + ": the open window the same size each time");
        expect(std::abs(o.synth->keptEditorScale() - percent / 100.0) < 0.01,
               "at " + where + ": the chosen size kept (" + juce::String(o.synth->keptEditorScale(), 4) + ")");
    }

    /** 0.18.4: the window inside the screen's work area, and its own painting reaching its last pixel row and column
        with the editor covering the window's content, measured in screen pixels. */
    void placedAndCovered(foldwin::Opened& o, const juce::String& where)
    {
        auto& window = *o.window;
        const auto m = o.recorder->take("placed");
        auto* peer = window.getPeer();
        if (peer == nullptr)
        {
            expect(false, "the window on the desktop");
            return;
        }
        MONITORINFO info {};
        info.cbSize = sizeof(info);
        (void) GetMonitorInfo(MonitorFromWindow(static_cast<HWND>(peer->getNativeHandle()), MONITOR_DEFAULTTONEAREST), &info);
        const juce::Rectangle<int> work { info.rcWork.left, info.rcWork.top, info.rcWork.right - info.rcWork.left, info.rcWork.bottom - info.rcWork.top };
        const double scale = juce::Desktop::getInstance().getGlobalScaleFactor() * peer->getPlatformScaleFactor();
        // the window's own painting: its logical size times the scale, against the screen pixels it holds
        const double bareRight = m.physical.client.getWidth() - window.getWidth() * scale;
        const double bareBottom = m.physical.client.getHeight() - window.getHeight() * scale;
        // the editor against the content the window holds for it, and where its right and bottom edges fall on the screen
        const auto editorOnScreen = window.getLocalArea(o.panel, o.panel->getLocalBounds()).toDouble() * scale;
        const double editorRightGap = m.physical.client.getWidth() - editorOnScreen.getRight();
        const double editorBottomGap = m.physical.client.getHeight() - editorOnScreen.getBottom();
        const double editorLeftGap = editorOnScreen.getX();
        logMessage("at " + where + ": the window on the screen " + m.physical.window.toString() + ", the work area " + work.toString() + "; above its top "
                   + juce::String(work.getY() - m.physical.window.getY()) + " px, past its foot " + juce::String(m.physical.window.getBottom() - work.getBottom())
                   + " px; the window's painting short of its right edge by " + juce::String(bareRight, 2) + " px and of its foot by " + juce::String(bareBottom, 2)
                   + " px; the editor " + m.editor.toString() + " in the content " + m.content.toString() + ", its edges " + juce::String(editorLeftGap, 2)
                   + " px in from the left, " + juce::String(editorRightGap, 2) + " from the right and " + juce::String(editorBottomGap, 2) + " from the foot");
        // the trace behind it (0.18.4): the editor's shape and limits, the window's logical bounds against the peer's, and
        // how often the editor took its holder's extra pixel
        if (auto* shape = o.panel->getConstrainer())
            logMessage("at " + where + ": the shape " + juce::String(shape->getFixedAspectRatio(), 5) + ", limits " + juce::String(shape->getMinimumWidth()) + " x "
                       + juce::String(shape->getMinimumHeight()) + " to " + juce::String(shape->getMaximumWidth()) + " x " + juce::String(shape->getMaximumHeight())
                       + "; the window " + window.getBounds().toString() + ", its peer " + peer->getBounds().toString() + " (the window times the scale: "
                       + juce::String(window.getWidth() * scale, 2) + " x " + juce::String(window.getHeight() * scale, 2) + " px); the holder's pixel taken "
                       + juce::String(o.panel->holderGivesForTesting) + " times");
        expect(work.contains(m.physical.window), "at " + where + ": the window " + m.physical.window.toString() + " inside the work area " + work.toString());
        expect(bareRight < 0.01 && bareBottom < 0.01, "at " + where + ": the window's painting reaches its last column and row (short by "
                                                         + juce::String(bareRight, 2) + " and " + juce::String(bareBottom, 2) + " px)");
        expect(m.editor.getWidth() == m.content.getWidth() && m.editor.getHeight() == m.content.getHeight(),
               "at " + where + ": the editor " + m.editor.toString() + " covers the content " + m.content.toString());
        expect(editorRightGap <= editorLeftGap + 0.01 && editorBottomGap <= editorLeftGap + 0.01,
               "at " + where + ": no more of the window's ground at the right (" + juce::String(editorRightGap, 2) + " px) or the foot ("
                   + juce::String(editorBottomGap, 2) + " px) than at the left (" + juce::String(editorLeftGap, 2) + " px)");
    }

    void cardRound(foldwin::Opened& o, const juce::String& card, const juce::String& where)
    {
        auto& panel = *o.panel;
        if (panel.board().map().find(card) == nullptr)
        {
            expect(false, card + ": not on the board");
            return;
        }
        // whole first, then through the sizes with the arrows, then Fold and the bigger arrow back
        (void) panel.clickForMcp(card + ".grow");
        (void) panel.clickForMcp(card + ".grow");
        panel.frameNow();
        (void) foldwin::settle();
        for (const auto* step : { ".shrink", ".shrink", ".grow", ".grow", ".fold", ".grow", ".grow" })
            click(o, card + step, where);
    }

    void click(foldwin::Opened& o, const juce::String& target, const juce::String& where)
    {
        auto& panel = *o.panel;
        auto& recorder = *o.recorder;
        if (target.endsWith(".fold") && panel.board().map().find(target) == nullptr)
            return; // no Fold on a card that is not whole
        const auto before = recorder.take("before " + target);
        recorder.moments.clear();
        recorder.recording = true;
        (void) panel.clickForMcp(target);
        recorder.moments.push_back(recorder.take("after the click"));
        panel.frameNow();
        recorder.moments.push_back(recorder.take("after the frame"));
        int message = 0;
        (void) foldwin::settle([&recorder, &message] { recorder.moments.push_back(recorder.take("after message " + juce::String(++message))); });
        panel.frameNow();
        recorder.moments.push_back(recorder.take("after the next frame"));
        recorder.recording = false;
        int moved = 0, lined = 0;
        const foldwin::Moment* first = nullptr;
        for (const auto& m : recorder.moments)
        {
            const bool windowMoved = m.physical != before.physical || m.window.getPosition() != before.window.getPosition();
            const bool boardMoved = std::abs(m.boardTop - before.boardTop) > 0.01 || m.board != before.board || m.editor != before.editor;
            moved += windowMoved ? 1 : 0;
            lined += boardMoved ? 1 : 0;
            if ((windowMoved || boardMoved) && first == nullptr)
                first = &m;
        }
        const auto& last = recorder.moments.back();
        const juce::String head = "at " + where + ", " + target;
        expect(moved == 0, head + ": the window kept its place and size on the screen in every moment (" + juce::String(moved) + " of "
                               + juce::String(static_cast<int>(recorder.moments.size())) + " moments differ)");
        expect(lined == 0, head + ": the editor and the board's top edge kept their place in every moment (" + juce::String(lined)
                               + " differ; rows above the board " + juce::String(before.rowsAbove(), 3) + " before)");
        expect(last.physical == before.physical && last.board == before.board, head + ": settled where it was");
        if (first != nullptr && reported < 6)
        {
            ++reported;
            juce::StringArray lines { "  " + before.said() };
            for (const auto& m : recorder.moments)
                lines.add("  " + m.said() + ", rows above the board " + juce::String(m.rowsAbove(), 3));
            logMessage(head + ", every moment:\n" + lines.joinIntoString("\n"));
        }
    }

    int reported = 0;
};

static WindowFoldTests windowFoldTests;

#else

class WindowFoldTests final : public juce::UnitTest
{
public:
    WindowFoldTests() : juce::UnitTest("Window (D579): a card folded and unfolded leaves the app's window and the board in place on the screen", "Interface") {}

    void runTest() override
    {
        beginTest("Windows' own window rounding only");
        logMessage("this group drives a real window at the system's scale on Windows; nothing to check here");
        expect(true);
    }
};

static WindowFoldTests windowFoldTests;

#endif
