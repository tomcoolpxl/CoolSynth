#include "PanelEditor.h"

#include "SynthAudioProcessor.h"
#include "interface/InterfaceModel.h"
#include "midi/ControllerSetup.h"
#include "parameters/ParameterIDs.h"
#include "parameters/v3/SlotParameters.h"
#include "plugin/panel/AccessTree.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Focus.h"
#include "plugin/panel/KeyRouter.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/ComputerKeys.h"
#include "plugin/panel/SaveSound.h"
#include "plugin/panel/TempoWell.h"
#include "plugin/panel/Controller.h"
#include "plugin/panel/Trace.h"
#include "plugin/panel/WindowFrame.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/HintPopup.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Prefs.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SmallBox.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/Sources.h"
#include "synth/v3/Part.h"
#include "ui/controls/Knob.h"

// ---- The editor round the board (D375, WP04) ---------------------------------------------------------------

namespace
{
    const juce::String dotWord(juce::CharPointer_UTF8(" \xc2\xb7 "));

    /** D604: the widest width the shape allows within `maxHeight`: the width there rounded to the nearest, one less while
        its own height (rounded) would pass the room. 785 of room with 996 high gives 1009 x 785, the room filled; the
        floor (1008) lost a row, and a width rounded up without the check let a height past the room through. */
    int widestWithin(int maxHeight, int designWidth, int designH)
    {
        int width = juce::roundToInt(static_cast<double>(maxHeight) * designWidth / designH);
        while (width > designWidth / 2 && juce::roundToInt(static_cast<double>(width) * designH / designWidth) > maxHeight)
            --width;
        return juce::jmax(designWidth / 2, width);
    }

    /** A control as WP11 writes it: "CC 74 ch 1". */
    juce::String shortControl(const coolsynth::midi::ControlId& control) { return control.describe().replace(", channel ", " ch "); }

    /** A mapping at MIDI learn's right in the knob menu (D448): "CC 74", the channel only when it is not 1. */
    juce::String mappingWords(const coolsynth::midi::ControlId& control)
    {
        const auto words = shortControl(control);
        return words.endsWith(" ch 1") ? words.dropLastCharacters(5) : words;
    }

    /** A learn's progress in WP11's words (D403). The controller setup's card keeps ControllerSetup's own words, which
        are read here by their fixed starts and put in the list's. */
    juce::String learnProgressWords(const juce::String& progress, const juce::String& what)
    {
        const juce::String escape(juce::CharPointer_UTF8(" \xc2\xb7 Esc: cancel"));
        if (progress.startsWith("Heard "))
        {
            const auto control = progress.fromFirstOccurrenceOf("Heard ", false, false).upToFirstOccurrenceOf(". ", false, false).replace(", channel ", " ch ");
            if (progress.contains("Now the other way"))
                return control + " received. Turn the other way, then release" + escape;
            if (progress.contains("a little more"))
                return control + " received. Turn a bit more, right then left" + escape;
        }
        if (progress.startsWith("That was a knob or fader"))
            return what + " needs a pad or button, not a knob.";
        return progress + escape;
    }

    /** What a name in the map is, for read_screen. */
    juce::String kindOf(juce::Component* c)
    {
        if (dynamic_cast<coolsynth::controls::Knob*>(c) != nullptr)
            return "knob";
        if (dynamic_cast<coolsynth::panel::Section*>(c) != nullptr)
            return "section";
        if (dynamic_cast<juce::TextEditor*>(c) != nullptr)
            return "text field";
        return {};
    }
}

PanelEditor::PanelEditor(SynthAudioProcessor& processor)
    : juce::AudioProcessorEditor(processor), synth(processor), model(processor.getInterfaceModel())
{
    coolsynth::panel::Board::Host host;
    host.showPrefs = [this] { showPreferences(); };
    host.knobMenu = [this](juce::Component& knob, const juce::String& head, int place) { showKnobMenu(knob, head, place); };
    host.heightChanged = [this] { fitToDesign(); };
    host.onFrame = [this] { everyFrame(); };
    host.takeKeys = [this] { coolsynth::panel::focus::moveTo(*this, coolsynth::panel::focus::How::mouse); };
    host.cancelLearn = [this] { (void) cancelLearning(); }; // pick mode starts (0.11.0, WP34 bundle 4)
    host.clearMacro = [this](int knob) { (void) clearMacro(knob); }; // 0.29.0: a macro place's x
    panelBoard = std::make_unique<coolsynth::panel::Board>(synth, std::move(host));
    addAndMakeVisible(*panelBoard);
    // Preferences (D399) is the board's; what it opens or changes beyond the board is the editor's
    auto& prefs = panelBoard->prefs();
    prefs.actions.saveSound = [this] { panelBoard->saveSound().show(); }; // the panel's own box (D417, WP10 chunk 8)
    prefs.actions.controllerSetup = [this] { showControllerSetup(false); };
    prefs.actions.resetDone = [this]
    {
        if (synth.getViewState().tab == 1)
            panelBoard->showTab(0); // layer A again, where sounds load after a reset (D404)
        model.resetView();
        panelBoard->catchUp();
    };
    prefs.actions.theme = [this](int theme)
    {
        synth.choosePanelTheme(theme);
        panelBoard->setSkin(synth.panelTheme(), synth.panelValueMarks());
        (void) followWindowGround(); // the app's window takes the new look's ground
    };
    prefs.actions.valueArcs = [this](bool on)
    {
        synth.choosePanelValueMarks(on);
        panelBoard->setSkin(synth.panelTheme(), synth.panelValueMarks());
    };
    // WINDOW SIZE (0.10.1, WP22 pick 1 A): the window at the size chosen, fitted where the screen is smaller (WP22's
    // rules as before); its line names the sizes too large for this screen
    prefs.actions.windowSize = [this](int percent)
    {
        synth.chooseWindowSize(percent);
        fitToDesign();
    };
    prefs.words.windowSize = [this]
    {
        // D604: the Editor view hidden and shown, the other three views as they are
        auto closed = synth.getViewState(), open = closed;
        closed.lidOpen = false; // 0.32.0 (D647): the pair's Play
        closed.playOpen = true;
        open.lidOpen = true;
        open.playOpen = false;
        return windowSizeWords(screenHeight(), closed.designHeight(), open.designHeight(), synth.keptEditorScale());
    };
    // The computer keyboard as piano keys, the app's (0.9.5, D474): the hint line's group and the letters on the keys
    auto& typing = panelBoard->typing();
    coolsynth::panel::HintLine::Typing group;
    group.shown = [this] { return synth.isApp() && ! inHost(); };
    group.on = [this] { return synth.computerKeysOn(); };
    group.hold = [this] { return model.holdOn(); };
    group.lowNote = [&typing] { return typing.lowNote(); };
    group.velocity = [&typing] { return typing.velocity(); };
    group.letter = [&typing](int place) { return typing.letterOf(place); };
    group.toggle = [this] { chooseComputerKeys(! synth.computerKeysOn()); };
    group.octaveDown = [this] { model.shiftOctave(-1); };
    group.octaveUp = [this] { model.shiftOctave(1); };
    group.toggleHold = [this] { model.toggleHold(); };
    panelBoard->hintLine().setTyping(std::move(group));
    panelBoard->keysRow().setLetters([this, &typing](int note) { return computerKeysPlay() ? typing.letterForNote(note) : juce::String(); });
    panelBoard->keysPlay = [this, &typing](const juce::KeyPress& key) { return computerKeysPlay() && typing.placeOf(key) != 0; };
    // The app's tempo with TAP (0.9.5, D474 A): the app's own; in a host the host's, shown only
    panelBoard->playStrip().appOwnsTempo = [this] { return synth.isApp() && ! inHost(); };
    // the opening's words name the player's own letters (0.9.5, WP19 Part 3)
    panelBoard->playStrip().homeRow = [&typing] { return typing.homeRow(); };
    // In a DAW, the CoolSynth whose window opened last drives the MiniLab (D211).
    synth.claimMiniLab();
    setWantsKeyboardFocus(true);
    setConstrainer(&shape); // 0.18.4: the panel's shape with a pixel of give (ShapeWithGive)
    setResizable(true, true);
    if (resizableCorner != nullptr)
        resizableCorner->setAccessible(false); // the mouse's (WP12): a window's size is the host's to a screen reader
    setTitle("CoolSynth");
    setFocusContainerType(FocusContainerType::focusContainer);
    shownHeight = designHeight();
    coolsynth::panel::trace("editor made, of processor " + juce::String::toHexString(reinterpret_cast<juce::pointer_sized_int>(&synth)) + ", the Editor view "
                            + (synth.getViewState().lidOpen ? "shown" : "hidden") + ", design height " + juce::String(shownHeight));
    // at the scale the project kept (the keeping paper), 1 for a new one; the screen still limits it
    const double kept = synth.keptEditorScale();
    setSize(juce::roundToInt(designWidth * kept), juce::roundToInt(shownHeight * kept));
    fitToDesign();
}

PanelEditor::~PanelEditor()
{
    coolsynth::panel::trace("editor gone, of processor " + juce::String::toHexString(reinterpret_cast<juce::pointer_sized_int>(&synth)));
    cancelLearning();
    // the keys' program-wide states (0.9.5) go with the window that set them
    coolsynth::panel::focus::spaceIsHold() = false;
    coolsynth::controls::keyOnlyShowsMark() = false;
    // A ▶ audition ends with the window (K2): the sound in work back, so the app's save on quitting and the host's
    // next save keep it, not the auditioned one.
    (void) synth.endPreview();
}

int PanelEditor::designHeight() const { return panelBoard != nullptr ? panelBoard->designHeight() : 614; }

int PanelEditor::screenHeight() const
{
    int area = 100000;
    if (screenForTesting.has_value())
        area = *screenForTesting;
    else if (screenForEveryEditorForTesting.has_value())
        area = *screenForEveryEditorForTesting;
    else
    {
        const auto& displays = juce::Desktop::getInstance().getDisplays();
        const auto* display = isOnDesktop() || getPeer() != nullptr ? displays.getDisplayForRect(getScreenBounds()) : nullptr;
        if (display == nullptr)
            display = displays.getPrimaryDisplay();
        if (display != nullptr)
            area = juce::roundToInt(display->userBounds.getHeight());
    }
    // U4: the app's window has a title bar and a frame the work area must hold too; a host's window is the host's
    const int frame = frameForTesting >= 0 ? frameForTesting : windowFrame().getTopAndBottom();
    return juce::jmax(100, area - frame);
}

juce::BorderSize<int> PanelEditor::windowFrame() const
{
    // The app's own window: the system's frame and title bar (JUCE's standalone window uses the native ones), and what
    // the window holds above or under the editor; nothing until the window is on the screen, nothing in a host
    if (! juce::JUCEApplicationBase::isStandaloneApp() && ! appForTesting)
        return {};
    auto* window = getTopLevelComponent();
    if (window == nullptr || window == this || ! window->isOnDesktop())
        return {};
    juce::BorderSize<int> frame;
    if (auto* peer = window->getPeer())
        if (const auto native = peer->getFrameSizeIfPresent())
            frame = *native;
    // what the window holds above the editor (its title bar and border) and under it (its border), from the editor's place
    // in it and the window's own border: not from the window's whole height, which at a scale such as 175 % comes from
    // whole screen pixels and reads a pixel more or less by turns (D579: each fit then found another room, asked another
    // size, and the window was resized and placed again on every fold)
    const int above = window->getLocalArea(this, getLocalBounds()).getY();
    int below = 0;
    if (auto* holder = dynamic_cast<juce::ResizableWindow*>(window))
        below = holder->getContentComponentBorder().getBottom();
    if (const int extra = above + below; extra > 0 && extra < 200)
        frame.setTop(frame.getTop() + extra);
    return frame;
}

juce::String PanelEditor::windowSizeWords(int screen, int closedHeight, int openHeight, double scale)
{
    // too large: the closed lid at that size taller than the screen (WP30: 150 and 200 at 785); the open lid is fitted
    // where the size in use makes it taller than the screen
    juce::StringArray tooLarge;
    for (const int percent : coolsynth::panel::Prefs::windowSizes)
        if (juce::roundToInt(closedHeight * percent / 100.0) > screen)
            tooLarge.add(juce::String(percent));
    juce::String words;
    if (! tooLarge.isEmpty())
        words << "Too large here: " << tooLarge.joinIntoString(", ") << ".";
    if (juce::roundToInt(openHeight * scale) > screen)
        words << (words.isEmpty() ? "" : " ") << "The open lid is fitted.";
    return words;
}

juce::Point<int> PanelEditor::placeOnScreen(juce::Rectangle<int> window, int frameTop, int frameBottom, juce::Rectangle<int> area)
{
    // U4: the foot and its frame above the work area's (the taskbar's top), then the title bar in view, which wins
    // when the window is too tall for both; across, inside the work area
    int y = juce::jmin(window.getY(), area.getBottom() - frameBottom - window.getHeight());
    y = juce::jmax(y, area.getY() + frameTop);
    int x = juce::jmin(window.getX(), area.getRight() - window.getWidth());
    x = juce::jmax(x, area.getX());
    return { x, y };
}

void PanelEditor::fitToDesign()
{
    // The window keeps its scale and takes the board's new height; the resize corner keeps the new shape; and the
    // height asked for is never more than the screen has: then the scale is lowered first (Live and Cubase break when
    // a plugin grows past the screen).
    const int h = designHeight();
    // the player's scale, not what a small screen forced on the last height (U4): the closed lid comes back to it
    const double scale = synth.keptEditorScale();
    shownHeight = h;
    const int maxHeight = screenHeight();
    if (auto* limits = getConstrainer())
    {
        limits->setFixedAspectRatio(static_cast<double>(designWidth) / h);
        // the widest the shape allows at the screen's height, its own height inside the room (widestWithin; D604: 1008 at 150 % on a 1356 room
        // gives 1721.9; rounded up, it let 1722 x 1356 through, a window that does not land on whole screen pixels: read
        // back a pixel taller, it stood 1.5 px over the work area's top); wholePixelSize
        // keeps the size asked inside these limits, so they never cut it off whole screen pixels (D579)
        limits->setSizeLimits(designWidth / 2, h / 2, widestWithin(maxHeight, designWidth, h), juce::jmax(h / 2, maxHeight));
    }
    int height = juce::roundToInt(scale * h);
    if (height > maxHeight)
        height = maxHeight;
    int width = juce::roundToInt(static_cast<double>(height) * designWidth / h);
    // 0.18.4: a size within a pixel of the plain one (a corner drag left it so) stays, as D579's rule has it; else
    // the size whose window lands on whole screen pixels
    const bool nearPlain = std::abs(width - getWidth()) <= 1 && std::abs(height - getHeight()) <= 1;
    {
        const auto whole = wholePixelSize(width, height, h, maxHeight);
        width = whole.x;
        height = whole.y;
    }
    coolsynth::panel::trace("fit: design height " + juce::String(h) + ", scale " + juce::String(scale, 4) + ", the screen " + juce::String(maxHeight)
                            + ", the editor is " + juce::String(getWidth()) + " x " + juce::String(getHeight()) + ", asks " + juce::String(width)
                            + " x " + juce::String(height));
    // the green flash (after 0.11.0): every section that shows has its picture made at the scale the new size gives
    // before the window grows, so its first frame only copies pictures
    const float boardScale = juce::jmin(static_cast<float>(width) / static_cast<float>(designWidth), static_cast<float>(height) / static_cast<float>(h));
    (void) panelBoard->prepareShown(boardScale);
    const bool grows = height > getHeight();
    // 0.16.1 (the owner's finding: a card unfolded and folded again moved the whole window a little): a fit that
    // changes neither the design height nor the size (a card folded or unfolded, anything else that lays the board out
    // again) leaves the window where the player put it; only the first fit and a real change place it on the screen
    // D579: at a scale such as 175 % the app's window holds whole screen pixels, and hands the editor a size a pixel off the
    // one asked; that is the size asked, not a change, or every fold resized the window and placed it again
    const bool unchanged = ! forceFit && fittedOnce && h == fittedHeight
                           && (nearPlain || (std::abs(width - getWidth()) <= 1 && std::abs(height - getHeight()) <= 1));
    forceFit = false;
    fittedOnce = true;
    fittedHeight = h;
    if (! unchanged && (width != getWidth() || height != getHeight()))
    {
        const juce::ScopedValueSetter<bool> guard(fitting, true);
        // 0.35.0 (the drawing loose-ends-2026-12-23, part 5): the app's window that grows past the work area's foot moves
        // up by just that much in the same step as it grows (the window's bounds set once), not a moment later
        if (! grows || ! growWindowInOneStep(width, height))
            setSize(width, height);
    }
    else
    {
        // the size the window gave, a pixel off the one asked, is laid out as the asked one would be: not taken as a
        // screen too small for it, nor kept as the player's scale. D604: nor the size asked itself, the editor's already:
        // kept, the whole-pixel size's scale became the player's and the next fit started from it (at 1.25, window size
        // 125 %: 1.25 gave 1587 x 1235, the closed lid then 1604 x 594 kept as 1.2531, the open lid 1619 x 1260 kept as
        // 1.2648); only the player's own resizing (a corner drag, a host's size) keeps a scale
        const juce::ScopedValueSetter<bool> guard(fitting, true);
        resized();
    }
    // the app's own window, grown: painted whole at once, not at the next screen refresh (the system's colour showed
    // in the new strip for about 120 ms)
    if (grows)
        (void) paintGrownWindowNow();
    // The app's own window follows the editor's size a moment later: then it is moved up if it grew past the screen's
    // foot (seen in the app, WP05's check: the open lid ran under the taskbar). A host places its own window.
    if (unchanged)
        return;
    ++placeAsksForTesting;
    if (juce::JUCEApplicationBase::isStandaloneApp() || appForTesting)
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<PanelEditor>(this)]
        {
            if (safe != nullptr)
                safe->keepOnScreen();
        });
}

void PanelEditor::ShapeWithGive::checkBounds(juce::Rectangle<int>& bounds, const juce::Rectangle<int>& previous, const juce::Rectangle<int>& limits, bool top,
                                            bool left, bool bottom, bool right)
{
    const auto asked = bounds;
    juce::ComponentBoundsConstrainer::checkBounds(bounds, previous, limits, top, left, bottom, right);
    // an edge dragged keeps the shape exactly; a size handed whole (the window's content) within a pixel of it is taken
    const bool handed = ! top && ! left && ! bottom && ! right;
    if (handed && getFixedAspectRatio() > 0.0 && std::abs(asked.getWidth() - bounds.getWidth()) <= 1 && std::abs(asked.getHeight() - bounds.getHeight()) <= 1
        && asked.getWidth() >= getMinimumWidth() && asked.getWidth() <= getMaximumWidth() && asked.getHeight() >= getMinimumHeight()
        && asked.getHeight() <= getMaximumHeight())
        bounds = asked;
}

juce::Point<int> PanelEditor::fittedSize() const
{
    const int h = designHeight();
    const int maxHeight = screenHeight();
    int height = juce::roundToInt(synth.keptEditorScale() * h);
    if (height > maxHeight)
        height = maxHeight;
    const int width = juce::roundToInt(static_cast<double>(height) * designWidth / h);
    return wholePixelSize(width, height, h, maxHeight);
}

juce::Point<int> PanelEditor::wholePixelSize(int width, int height, int designH, int maxHeight) const
{
    if (designH <= 0)
        return { width, height };
    // D604: never wider than the shape allows at the screen's height (fitToDesign's limits, rounded down): the plain
    // width there, rounded to the nearest (1722 for 1721.9), was cut by the limits to 1721 x 1355
    const int maxWidth = widestWithin(maxHeight, designWidth, designH);
    if (width > maxWidth)
    {
        width = maxWidth;
        height = juce::jmin(maxHeight, juce::roundToInt(static_cast<double>(width) * designH / designWidth));
    }
    auto* window = ownWindow();
    auto* peer = window != nullptr && window->isOnDesktop() ? window->getPeer() : nullptr;
    if (peer == nullptr)
        return { width, height };
    // what the window holds round the editor (its title bar and border): the window's size is the editor's and that
    const auto inWindow = window->getLocalArea(this, getLocalBounds());
    const auto border = window->getContentComponentBorder();
    const int across = inWindow.getX() + border.getRight(), down = inWindow.getY() + border.getBottom();
    if (across < 0 || across > 200 || down < 0 || down > 200)
        return { width, height };
    // JUCE's own steps (juce_ScalingHelpers.h, the Windows peer's setBounds): the size times the global scale rounded,
    // that times the system's scale rounded to screen pixels, and back. A size lands when it comes back the same and the
    // window's painting, its size times both scales, reaches the last screen pixel
    // D604: the way back is the Windows peer's getBounds, which rounds the screen pixels over the system's scale UP to
    // the next whole pixel (getSmallestIntegerContainer), not to the nearest: at 1.00 (a global 0.571 on the system's
    // 1.75) the window asked 1276 x 1031 held 1276 x 1031 screen pixels, read back as a peer of 730 x 590 (729.1 and
    // 589.1 rounded up) and so a window of 1278 x 1032, its content 2 x 1 larger than the editor
    const float global = window->getDesktopScaleFactor();
    const auto platform = static_cast<float>(peer->getPlatformScaleFactor());
    const bool scaled = std::abs(global - 1.0f) > 1.0e-5f;
    const auto lands = [global, platform, scaled](int size)
    {
        const int unscaled = scaled ? juce::roundToInt(static_cast<float>(size) * global) : size;
        const int pixels = juce::roundToInt(static_cast<float>(unscaled) * platform);
        const int back = static_cast<int>(std::ceil(static_cast<float>(pixels) / platform));
        const int again = scaled ? juce::roundToInt(static_cast<float>(back) / global) : back;
        return again == size && static_cast<double>(size) * global * platform >= static_cast<double>(pixels) - 0.01;
    };
    // the nearest height that lands with its width, the smaller first; never over the screen's room. 0.25.1: up to 16
    // away (the 994 high start at 150 % on 1.75 with a scale of 1.00 lands first 14 lower, 1902 x 1477; within 12 none
    // landed, and the plain 1920 x 1491 gave the window 1926 x 1494 round an editor of 1924)
    for (int step = 0; step <= 16; ++step)
        for (const int sign : { -1, 1 })
        {
            if (step == 0 && sign == 1)
                continue;
            const int tryHeight = height + sign * step;
            if (tryHeight < designH / 2 || tryHeight > maxHeight)
                continue;
            const int tryWidth = step == 0 ? width : juce::roundToInt(static_cast<double>(tryHeight) * designWidth / designH);
            if (tryWidth > maxWidth)
                continue; // the screen's room in width too (D604)
            // and a size the window's fixed shape keeps: its width from the height and its height from the width both come
            // back the same, well away from a half (at 125 % a height whose width was 1607.5 gave the window 1608 and the
            // editor 1607, a logical pixel of the window's ground at its right)
            const double ratio = static_cast<double>(designWidth) / designH;
            const bool keptShape = std::abs(tryHeight * ratio - tryWidth) < 0.4 && std::abs(tryWidth / ratio - tryHeight) < 0.4;
            if (keptShape && lands(tryWidth + across) && lands(tryHeight + down))
                return { tryWidth, tryHeight };
        }
    return { width, height };
}

juce::ResizableWindow* PanelEditor::ownWindow() const
{
    if (! juce::JUCEApplicationBase::isStandaloneApp() && ! ownsWindowForTesting && ! appForTesting)
        return nullptr; // a host's window is the host's
    auto* window = dynamic_cast<juce::ResizableWindow*>(getTopLevelComponent());
    return static_cast<const juce::Component*>(window) != static_cast<const juce::Component*>(this) ? window : nullptr;
}

// 0.25.0 (D604): the designer's page ground (#050708) round the board
juce::Colour PanelEditor::windowGround() const { return panelBoard->skin().colours.page; }

std::optional<juce::Colour> PanelEditor::followWindowGround()
{
    auto* window = ownWindow();
    if (window == nullptr)
        return std::nullopt;
    const auto ground = windowGround();
    // what shows where nothing has painted yet: the window's own ground (the standalone fills its content with the
    // look and feel's colour, covered by the editor), and on Windows 11 the frame the system draws
    window->setBackgroundColour(ground);
    bool system = false;
    if (auto* peer = window->getPeer(); peer != nullptr && window->isOnDesktop())
        system = coolsynth::panel::windowFrame::setColours(peer->getNativeHandle(), ground);
    coolsynth::panel::trace("the window's ground " + ground.toDisplayString(false) + (system ? ", the caption and border too" : ""));
    return ground;
}

void PanelEditor::parentHierarchyChanged()
{
    juce::AudioProcessorEditor::parentHierarchyChanged();
    (void) followWindowGround();
}

bool PanelEditor::paintGrownWindowNow()
{
    auto* window = ownWindow();
    if (window == nullptr || ! window->isOnDesktop() || ! window->isVisible() || ! window->isOpaque())
        return false;
    auto* peer = window->getPeer();
    if (peer == nullptr || (peer->getStyleFlags() & juce::ComponentPeer::windowIsSemiTransparent) != 0)
        return false;
    return coolsynth::panel::windowFrame::paintNow(peer->getNativeHandle());
}

bool PanelEditor::growWindowInOneStep(int width, int height)
{
    if (! juce::JUCEApplicationBase::isStandaloneApp() && ! appForTesting)
        return false;
    auto* window = getTopLevelComponent();
    if (window == nullptr || window == this || ! window->isOnDesktop() || ! getTransform().isIdentity())
        return false;
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(window->getScreenBounds());
    if (display == nullptr)
        return false;
    juce::BorderSize<int> outside;
    if (auto* peer = window->getPeer())
        if (const auto native = peer->getFrameSizeIfPresent())
            outside = *native;
    // the window as it will be: the editor's growth added to it, its top-left kept
    const auto grown = window->getBounds().withSize(window->getWidth() + (width - getWidth()), window->getHeight() + (height - getHeight()));
    const auto at = placeOnScreen(grown, outside.getTop(), outside.getBottom(), display->userBounds.toNearestInt());
    if (at.y >= window->getY())
        return false; // room under it: the window only grows, as before
    ++oneStepMovesForTesting;
    window->setBounds(grown.withPosition(at.x, at.y)); // the window's content hands the editor its new size
    if (getWidth() != width || getHeight() != height)
        setSize(width, height); // a window that gave another size: the editor takes the one asked, as before
    return true;
}

void PanelEditor::keepOnScreen()
{
    auto* window = getTopLevelComponent();
    if (window == nullptr || window == this || ! window->isOnDesktop())
        return;
    // the window's frame is known now: a size made before it was (the first start) is made smaller first (U4)
    if (getHeight() > screenHeight())
    {
        fitToDesign();
        return;
    }
    // 0.18.4: and its scale: a size made before it was is taken to whole screen pixels, asked once for each size
    if (const auto whole = fittedSize(); whole != juce::Point<int>(getWidth(), getHeight()) && whole != wholeAsked)
    {
        wholeAsked = whole;
        forceFit = true;
        fitToDesign();
        return;
    }
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(window->getScreenBounds());
    if (display == nullptr)
        return;
    // 0.18.4: only the system's frame lies outside the window's bounds; JUCE's own title bar and border are inside
    // them (windowFrame counts those too, for the room the editor has: placed with them, a window fitted to the
    // screen's height sat 28 under the work area's top and ran 28 under the taskbar)
    juce::BorderSize<int> outside;
    if (auto* peer = window->getPeer())
        if (const auto native = peer->getFrameSizeIfPresent())
            outside = *native;
    const auto at = placeOnScreen(window->getBounds(), outside.getTop(), outside.getBottom(), display->userBounds.toNearestInt());
    if (at != window->getPosition())
        window->setTopLeftPosition(at);
}

void PanelEditor::paint(juce::Graphics& g)
{
    // round the board when a host gives a size of another shape (the board is centred in it)
    g.fillAll(panelBoard->skin().colours.page);
}

void PanelEditor::parentSizeChanged()
{
    // The window's pixel comes while the holder is still following the editor's own new size (JUCE's standalone holder
    // then moves the editor without sizing it): looked at once that is done, a moment later
    if (getParentComponent() == nullptr || ownWindow() == nullptr || holderCheckPending)
        return;
    holderCheckPending = true;
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<PanelEditor>(this)]
    {
        if (safe == nullptr)
            return;
        safe->holderCheckPending = false;
        auto* holder = safe->getParentComponent();
        if (holder == nullptr)
            return;
        const int width = holder->getWidth() - safe->getX(), height = holder->getHeight() - safe->getY();
        const int wider = width - safe->getWidth(), taller = height - safe->getHeight();
        coolsynth::panel::trace("holder: " + juce::String(width) + " x " + juce::String(height) + " round the editor's " + juce::String(safe->getWidth())
                                + " x " + juce::String(safe->getHeight()));
        if ((wider == 0 && taller == 0) || wider < 0 || taller < 0 || wider > 1 || taller > 1)
            return;
        // a pixel of give, laid out as the size fitToDesign asked (not kept as the player's scale)
        ++safe->holderGivesForTesting;
        const juce::ScopedValueSetter<bool> guard(safe->fitting, true);
        safe->setSize(width, height);
    });
}

void PanelEditor::resized()
{
    coolsynth::panel::trace("resized: the editor is " + juce::String(getWidth()) + " x " + juce::String(getHeight()) + ", design height "
                            + juce::String(designHeight()) + (fitting ? ", fitting to the screen" : ""));
    if (! fitting && getHeight() > screenHeight())
    {
        // never taller than the screen: the scale is lowered to fit
        const juce::ScopedValueSetter<bool> guard(fitting, true);
        const int height = screenHeight();
        setSize(juce::roundToInt(static_cast<double>(height) * designWidth / designHeight()), height);
        return;
    }
    // A host may refuse or undo the size asked for: the board then scales to fit what it was given, centred
    const float w = static_cast<float>(designWidth), h = static_cast<float>(designHeight());
    const float scale = juce::jmin(static_cast<float>(getWidth()) / w, static_cast<float>(getHeight()) / h);
    // kept with the project: the window opens at it again (the keeping paper); but not a size the screen forced, where
    // the player's larger one would not fit (U4, as Serum 2 and Pigments keep a chosen size apart from the window's)
    // 0.22.0 (TODO's lead finding with 0.18.4): "the screen's height" is the fitted size's, which whole screen pixels may
    // put a few pixels under the screen (wholePixelSize); a resize at that size, handed back by the window, was taken as
    // the player's scale, so the closed lid stayed at the fitted size and the width moved 2 px on every toggle
    const int screenFit = juce::jmin(screenHeight(), fittedSize().y);
    const bool forced = getHeight() >= screenFit - 1 && synth.keptEditorScale() * h > static_cast<double>(getHeight()) + 1.0;
    // nor a size fitToDesign asked at the kept scale: its whole pixels would round the scale down a little at each
    // change of height (0.10.0: the lid's 869, an odd height, at 50 % came back 1 px smaller each time)
    if (scale > 0.0f && ! forced && ! fitting)
        synth.keepEditorScale(scale);
    // Centred on whole pixels: a window a pixel off the shape (the app's window at 175 % comes out 1281 wide, and JUCE's
    // standalone holder hands the editor that width with the height kept) leaves a pixel of edge, not a board half a
    // pixel over, whose kept images would all be resampled
    panelBoard->setTransform(juce::AffineTransform::scale(scale).translated(std::floor((static_cast<float>(getWidth()) - w * scale) * 0.5f),
                                                                             std::floor((static_cast<float>(getHeight()) - h * scale) * 0.5f)));
    panelBoard->scaleChanging();
}

void PanelEditor::frameNow() { panelBoard->catchUp(); }

void PanelEditor::everyFrame()
{
    // A Learn taken over by another CoolSynth window: this one's prompt goes.
    const auto& setup = coolsynth::midi::ControllerSetup::instance();
    if (learningHere && ! setup.learningWith(learnToken))
    {
        learningHere = false;
        model.setLearnTarget({});
        panelBoard->setNotice({}, 1);
    }
    // A learn listening in another CoolSynth window: every mapped control is silent here meanwhile, said (WP26 C13)
    if (const bool elsewhere = setup.learningElsewhere(&synth.getControllerInput()); elsewhere != otherLearnSaid)
    {
        otherLearnSaid = elsewhere;
        panelBoard->setNotice(elsewhere ? juce::String("A MIDI learn in another CoolSynth window is listening.") : juce::String(), elsewhere ? 0 : 1);
    }
    // The controller's word (D211): a ready setup found, said once in this program for a while; not while a Learn listens.
    if (setup.noticeSerial() != shownSetupNotice && ! learningHere)
    {
        shownSetupNotice = setup.noticeSerial();
        panelBoard->setNotice(setup.noticeText(), 9000);
    }
    // The computer keys (0.9.5): a window that lost the keyboard's focus lets every key go (a key let go elsewhere
    // never reaches it); else the keys read once more, so a key let go in a moment no key event came still ends
    auto& typing = panelBoard->typing();
    if (! computerKeysPlay())
    {
        typing.releaseAll();
        return;
    }
   #if JUCE_MAC
    // The Mac (0.11.2): the app's window opens, and comes back to the front, with the keyboard's focus on no control
    // or on the window itself. Its keys then never reach the panel: the computer keys played nothing until a click on
    // a knob or in the search field. The panel takes the focus whenever its own window has the keyboard and nothing
    // inside any window holds it; a control, a box or a dialog that holds it keeps it.
    if (auto* peer = getPeer(); peer != nullptr && peer->isFocused() && isShowing()
                                && juce::Component::getCurrentlyModalComponent() == nullptr)
        if (auto* held = juce::Component::getCurrentlyFocusedComponent(); held == nullptr || held == getTopLevelComponent())
            grabKeyboardFocus();
   #endif
    bool active = true;
    if (windowActiveForTesting.has_value())
        active = *windowActiveForTesting;
    else if (auto* peer = getPeer())
        active = peer->isFocused() || juce::Process::isForegroundProcess();
    if (! active && ! typing.heldFromOutside())
        typing.releaseAll();
    else if (! typing.placesDown().empty())
        (void) typing.readKeys(false, true);
    if (++lettersRead % 60 == 0)
        typing.readLetters(); // a layout switched while the app runs: its letters on the panel within a second
}

juce::String PanelEditor::computerKeysSay()
{
    auto& typing = panelBoard->typing();
    if (! synth.isApp() || inHost())
        return "none in a host (the host's keys)";
    if (! synth.computerKeysOn())
        return "off (Keys on the hint line switches them on)";
    const auto name = [](int n) { return juce::MidiMessage::getMidiNoteName(n, true, true, 4); };
    juce::StringArray held, notes;
    for (const int p : typing.placesDown())
        held.add(coolsynth::panel::ComputerKeys::usNameOf(p));
    for (const int n : typing.notesSounding())
        notes.add(name(n));
    return "on, layout " + typing.layout().name + " (" + typing.letterOf(coolsynth::panel::ComputerKeys::placeA) + " plays "
           + name(typing.lowNote()) + "), octave " + name(typing.lowNote()) + " to " + name(typing.lowNote() + 17) + ", velocity "
           + juce::String(typing.velocity()) + ", Hold " + (model.holdOn() ? "on" : "off") + ", held "
           + (held.isEmpty() ? juce::String("none") : held.joinIntoString(" ")) + ", sounding "
           + (notes.isEmpty() ? juce::String("none") : notes.joinIntoString(" "));
}

juce::String PanelEditor::computerKeysForMcp(const juce::StringArray& held, std::optional<bool> hold, std::optional<bool> on)
{
    if (! synth.isApp() || inHost())
        return "Not here: the computer keys are the app's; in a host the keys are the host's.";
    if (on.has_value() && *on != synth.computerKeysOn())
        chooseComputerKeys(*on);
    if (hold.has_value() && *hold != model.holdOn())
        model.toggleHold();
    auto& typing = panelBoard->typing();
    std::set<int> places;
    juce::StringArray unknown;
    for (const auto& k : held)
        if (k.trim().isNotEmpty())
        {
            if (const int p = coolsynth::panel::ComputerKeys::placeNamed(k); p != 0)
                places.insert(p);
            else
                unknown.add(k.trim());
        }
    if (! unknown.isEmpty())
        return "Not a computer key: " + unknown.joinIntoString(", ") + " (A S D F G H J K L ; ' W E T Y U O P Z X C V Space).";
    if (synth.computerKeysOn())
    {
        const bool wasEmpty = places.empty();
        typing.holdFromOutside(std::move(places));
        (void) typing.readKeys(true);
        if (typing.takeSpace())
            model.toggleHold();
        if (wasEmpty)
            typing.holdFromOutside(std::nullopt);
    }
    panelBoard->catchUp();
    frameNow();
    return "Computer keys: " + computerKeysSay();
}

bool PanelEditor::computerKeysPlay() const { return synth.isApp() && ! inHost() && synth.computerKeysOn(); }

bool PanelEditor::computerKeysMayStart() const
{
    const auto mods = juce::ModifierKeys::currentModifiers;
    if (mods.isCommandDown() || mods.isCtrlDown() || mods.isAltDown())
        return false;
    if (dynamic_cast<juce::TextEditor*>(coolsynth::panel::focus::current()) != nullptr)
        return false;
    return ! panelBoard->menu().showing() && ! panelBoard->smallBox().showing() && ! panelBoard->saveSound().showing()
           && ! panelBoard->browser().showing();
}

void PanelEditor::chooseComputerKeys(bool on)
{
    synth.chooseComputerKeys(on);
    if (! on)
        panelBoard->typing().releaseAll();
}

void PanelEditor::showControllerSetup(bool stepByStep)
{
    // the etched card on the board (D411), over Preferences
    auto& card = panelBoard->controllerCard();
    card.show();
    if (stepByStep)
        card.startSteps();
}

void PanelEditor::showPreferences()
{
    panelBoard->prefs().show();
}

void PanelEditor::typeSearch(const juce::String& text) { panelBoard->typeSearch(text); }

bool PanelEditor::closeCards()
{
    // Escape stops a Learn and closes Prefs or the controller card first (D197, D211); the topmost box first: an open
    // menu, then a small box (D425, WP10 chunk 6)
    if (panelBoard->endArm()) // an armed macro first (WP35): left selected, an opened card stays
        return true;
    if (panelBoard->endPick()) // pick mode first (0.11.0, WP34 bundle 4): an opened card stays
        return true;
    if (panelBoard->endMacroSelection()) // a selected macro (after 0.11.0): its outline goes, the rest stays
        return true;
    if (cancelLearning())
        return true;
    if (auto& rack = panelBoard->rack(); rack.dragOn()) // a source dragged onto a knob (WP09): put back, nothing added
    {
        rack.cancelDrag();
        panelBoard->hintDrag();
        return true;
    }
    if (auto& menu = panelBoard->menu(); menu.showing())
    {
        menu.close(0);
        return true;
    }
    if (auto& box = panelBoard->smallBox(); box.showing())
    {
        box.cancel();
        return true;
    }
    if (auto& box = panelBoard->rack().box(); box.isOpen()) // the knob's box (WP06), as a click beside it (TODO 54)
    {
        box.close();
        return true;
    }
    if (auto& rack = panelBoard->rack(); rack.bigScreenOpen()) // the opened card (WP34) or the LFO editor (0.33.0), after the knob's box
    {
        rack.fold();
        return true;
    }
    if (auto& arps = panelBoard->arpBox(); arps.fullShown() != coolsynth::panel::ArpBox::Full::none) // 0.32.0: the Arp's or Chord's full view
    {
        arps.closeFull();
        return true;
    }
    if (panelBoard->closeSoundList()) // the sound list's popup (D604), after the menu and the small box it opens
        return true;
    if (auto& box = panelBoard->saveSound(); box.showing())
    {
        box.pressCancel(); // its Replace step back to the name first, as its Cancel (D429)
        return true;
    }
    if (auto& browser = panelBoard->browser(); browser.showing())
    {
        browser.escape(); // a ▶ audition ends first, a second Escape closes (WP14)
        return true;
    }
    if (auto& card = panelBoard->controllerCard(); card.showing())
    {
        if (card.stepping())
            card.endSteps(); // the guided setup back to the card, as the old card's Escape did
        else
            card.hide();
        return true;
    }
    if (! panelBoard->prefs().showing())
        return false;
    panelBoard->prefs().hide();
    return true;
}

bool PanelEditor::inHost() const noexcept { return synth.inDaw() || inHostForTesting; }

bool PanelEditor::keyPressed(const juce::KeyPress& key)
{
    namespace focus = coolsynth::panel::focus;
    const int code = key.getKeyCode();
    if (key == juce::KeyPress::escapeKey && closeCards())
        return true;
    // Tab and Shift+Tab walk every control, F6 and Shift+F6 jump between regions (WP12); a dialog keeps them inside it
    const auto mods = key.getModifiers();
    if (code == juce::KeyPress::tabKey && ! mods.isCommandDown() && ! mods.isAltDown() && ! panelBoard->menu().showing())
        return panelBoard->tabFocus(! mods.isShiftDown());
    if (code == juce::KeyPress::F6Key && ! mods.isCommandDown() && ! mods.isAltDown() && ! panelBoard->menu().showing())
        return panelBoard->jumpRegion(! mods.isShiftDown());
    // any other key is the player's next action: the notice's Undo button goes (q13 A); Tab and F6 above walk to it,
    // and Return or Space on it reach the button itself, not this
    (void) panelBoard->hintLine().endUndo();
    // Ctrl+Tab and Ctrl+Shift+Tab: the lid's tabs, with the lid open (WP12), round
    if (code == juce::KeyPress::tabKey && mods.isCommandDown() && ! mods.isAltDown() && ! panelBoard->menu().showing())
    {
        const auto& view = synth.getViewState();
        if (! view.lidOpen || panelBoard->modalShowing())
            return false;
        panelBoard->showTab((view.tab + (mods.isShiftDown() ? 2 : 1)) % 3);
        return true;
    }
    // Shift+F10: the focused control's menu, else the one under the pointer, as the Menu key (WP11, D447, WP12)
    if (key == juce::KeyPress(juce::KeyPress::F10Key, juce::ModifierKeys::shiftModifier, 0) && ! panelBoard->menu().showing())
        return openMenuForKeys();
    if (auto& box = panelBoard->smallBox(); box.showing()) // an open small box takes the keys, Enter its main action (D425)
    {
        if (key == juce::KeyPress::returnKey)
            box.takeMainAction();
        return true;
    }
    if (auto& box = panelBoard->saveSound(); box.showing()) // Save sound takes the keys: Enter saves (D425)
    {
        (void) box.keyPressed(key);
        return true;
    }
    if (auto& browser = panelBoard->browser(); browser.showing()) // up and down, Enter, Ctrl+F (D415, D429)
    {
        if (browser.keyPressed(key))
            return true;
        if (key != juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0) && key != juce::KeyPress('y', juce::ModifierKeys::commandModifier, 0))
            return false; // never the closed list's keys under it
    }
    // WP39 (Q2 A): Delete or Backspace clears the card in hand, as its x (one undo step, the notice and Undo); not while
    // a macro is armed (it takes them first), a menu or a text box is open, or a dialog shows; a focused knob keeps its
    // own Delete (back to its start, SettingValue)
    if ((code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey) && ! mods.isAnyModifierKeyDown())
    {
        const auto& view = synth.getViewState();
        auto* f = focus::current();
        const bool typing = dynamic_cast<juce::TextEditor*>(f) != nullptr;
        if (view.lidOpen && view.tab < 2 && panelBoard->armedMacro() == 0 && ! panelBoard->menu().showing() && ! typing && ! panelBoard->modalShowing()
            && ! synth.gestureHeld() && panelBoard->rack().clearCardInHand())
        {
            panelBoard->catchUp();
            return true;
        }
        // 0.22.0 (D591): on the Matrix tab, where the modulation section shows too, Delete removes the selected Matrix line
        // (one undo step, as its x); a fixed connection has none
        if (view.lidOpen && view.tab == 2 && panelBoard->armedMacro() == 0 && ! panelBoard->menu().showing() && ! typing && ! panelBoard->modalShowing()
            && ! synth.gestureHeld())
            if (auto& m = panelBoard->matrix(); juce::isPositiveAndBelow(m.selection(), static_cast<int>(m.lines().size()))
                                                && ! m.lines()[static_cast<std::size_t>(m.selection())].fixed)
            {
                m.removeLine(m.selection());
                panelBoard->catchUp();
                return true;
            }
        if (! panelBoard->soundListOpen()) // D604: Backspace goes back a level in the sound list's popup alone
            return false;
    }
    // Ctrl+S (K12, 0.9.5): Save sound, in the app; a host keeps it for saving its project
    if (key == juce::KeyPress('s', juce::ModifierKeys::commandModifier, 0))
    {
        if (! synth.isApp() || inHost())
            return false;
        panelBoard->saveSound().show();
        return true;
    }
    if (key == juce::KeyPress('f', juce::ModifierKeys::commandModifier, 0)) // Ctrl+F: the search field (D373)
    {
        panelBoard->focusSearch();
        return true;
    }
    // Ctrl+C and Ctrl+V (WP11, WP12): the slot or modulator with the keyboard focus first, only while its mark shows and
    // it is in view (WP27 repair: a knob turned with the mouse, or a card the lid hid, is not the target), as Space does;
    // else the one under the pointer
    // 0.33.0: Ctrl+X and Ctrl+D, Cut and Duplicate of the card, as Bitwig's
    const bool cut = key == juce::KeyPress('x', juce::ModifierKeys::commandModifier, 0), twin = key == juce::KeyPress('d', juce::ModifierKeys::commandModifier, 0);
    if (const bool copy = key == juce::KeyPress('c', juce::ModifierKeys::commandModifier, 0); copy || cut || twin || key == juce::KeyPress('v', juce::ModifierKeys::commandModifier, 0))
    {
        if (! copy && synth.gestureHeld())
        {
            panelBoard->sayHeld(); // a held drag is one step: a paste waits for the mouse (WP15)
            return true;
        }
        auto& rack = panelBoard->rack();
        auto* focused = focus::current();
        if (focused != nullptr && ! (focus::cameByKeys() && focus::shownWithin(focused, panelBoard.get())))
            focused = nullptr;
        for (auto* at : { focused, panelBoard->pointedAt() })
            if (at != nullptr && panelBoard->isParentOf(at) && (copy ? rack.copyAt(at) : cut ? rack.cutAt(at) : twin ? rack.duplicateAt(at) : rack.pasteAt(at)))
            {
                panelBoard->catchUp();
                return true;
            }
        return false;
    }
    // WP12, WP15 E9: on the hint line and said, "Undo: B · P1 Ladder · Cutoff (in layer B)", "Nothing to undo"; while a
    // drag is held, refused until the mouse is let go
    if (key == juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0) || key == juce::KeyPress('y', juce::ModifierKeys::commandModifier, 0))
    {
        // In a host, a key with nothing to undo or redo is the host's, its own undo (the keeping paper; a plugin hands
        // back the keys it does not use, JUCE forum "Cmd+Z is intercepted by plugin host")
        const bool redo = key.getKeyCode() == 'y' || key.getKeyCode() == 'Y';
        if (inHost() && ! synth.gestureHeld() && ! (redo ? synth.canRedo() : synth.canUndo()))
            return false;
        panelBoard->undoStep(redo);
        return true;
    }
    // The computer keys' own (0.9.5): a letter of theirs is played, never typed elsewhere; Space, unless a focused control
    // with its mark took it, is Hold. The key state already played it (keyStateChanged); a press only says it was theirs.
    if (computerKeysPlay() && ! panelBoard->menu().showing())
        if (const int place = panelBoard->typing().placeOf(key); place != 0)
        {
            if (place == coolsynth::panel::ComputerKeys::placeSpace && panelBoard->typing().takeSpace())
                model.toggleHold();
            return true;
        }
    // The sound list: up and down move through it, Page Up and Down five rows, Home and End to its ends, Enter loads
    // the row, Backspace goes back one level (D181; Escape closes the popup since D604). The pad numbers are gone with
    // the pads. While its popup is open they work the list whatever a controller's knobs are on (D404). Only from the
    // editor itself (WP12): a key a focused control does not use is never taken by the list (Up on a focused button does
    // not move the list). With the popup closed the keys are no one's.
    if (auto* f = focus::current(); f != nullptr && f != this && f != panelBoard.get() && isParentOf(f)
                                     && dynamic_cast<coolsynth::panel::Section*>(f) == nullptr)
        return false;
    // D604: the list is a popup under the sound's name; its keys work while it is open
    if (! panelBoard->soundListOpen())
        return false;
    // Only once the list was clicked: an arrow meant for the host never loads a sound (the keeping paper), and in the
    // app an arrow after a click on a knob or the keys never loads one by a focus nobody sees (U5, 0.9.5)
    if (! panelBoard->listHasKeys())
        return false;
    // the list's cursor loads where it lands (D389, WP10 chunk 6); not while a drag is held (WP15)
    if (synth.gestureHeld()
        && (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey || code == juce::KeyPress::pageUpKey || code == juce::KeyPress::pageDownKey
            || code == juce::KeyPress::homeKey || code == juce::KeyPress::endKey || code == juce::KeyPress::returnKey))
    {
        panelBoard->sayHeld();
        return true;
    }
    if (code == juce::KeyPress::upKey) model.cursorBrowser(-1);
    else if (code == juce::KeyPress::downKey) model.cursorBrowser(1);
    else if (code == juce::KeyPress::pageUpKey) model.cursorBrowser(-5);
    else if (code == juce::KeyPress::pageDownKey) model.cursorBrowser(5);
    else if (code == juce::KeyPress::homeKey) model.cursorBrowser(-10000);
    else if (code == juce::KeyPress::endKey) model.cursorBrowser(10000);
    else if (code == juce::KeyPress::escapeKey || code == juce::KeyPress::backspaceKey) model.browserBack();
    else if (code == juce::KeyPress::returnKey) model.pressBrowser();
    else
        return false;
    panelBoard->catchUp();
    return true;
}

// ---- The controller, one control at a time (D211) --------------------------------------------------------------

bool PanelEditor::cancelLearning()
{
    if (! learningHere)
        return false;
    learningHere = false;
    coolsynth::midi::ControllerSetup::instance().stopLearning(learnToken); // only this panel's own (review of D211)
    model.setLearnTarget({}); // its knob's ring and tag go (WP27 pick 3 A)
    panelBoard->setNotice({}, 1);
    return true;
}

void PanelEditor::showKnobMenu(juce::Component& near, const juce::String& head, int placeNumber)
{
    // One knob menu for every knob (WP11 bundle 1, D402's drawing, D448's picks): its head the place, Reset (as a
    // double-click), Enter value…, MIDI learn with the mapping at its right, Remove MIDI mapping, MIDI controller setup…,
    // Lock through sound changes, and Host › with the host's own rows for the setting where the host gives any. On a
    // rack's knob Modulate with › and its modulations, each with Remove, and Remove all modulation (WP15 E13).
    namespace cm = coolsynth::midi;
    using Item = coolsynth::panel::Menu::Item;
    // a knob, or the lid's Balance, Detune and Spread (WP15 bundle 6): the same menu, the rack's rows on a rack's knob only
    auto* control = dynamic_cast<coolsynth::controls::SettingControl*>(&near);
    if (control == nullptr)
        return;
    auto* knob = &near;
    auto* parameter = control->parameter();
    const auto parameterId = parameter != nullptr ? parameter->getParameterID() : juce::String();
    // a knob that learns a controller's place (the faders: Layer A, Layer B, Effects 10 to 12, Volume 9), else its setting
    const bool byPlace = placeNumber >= 9 && placeNumber <= 12;
    const auto place = placeNumber == 9 ? cm::Place::fader4
                                        : static_cast<cm::Place>(static_cast<int>(cm::Place::fader1) + juce::jlimit(0, 2, placeNumber - 10));
    const auto& map = cm::ControllerSetup::instance().map();
    std::optional<cm::ControlId> mapped;
    if (byPlace)
    {
        if (const auto* link = map.linkOf(place))
            mapped = link->control;
    }
    else if (parameterId.isNotEmpty())
        if (const auto* link = map.linkOf(parameterId))
            mapped = link->control;

    const auto row = [](int id, const juce::String& text, const juce::String& right = {}, bool enabled = true)
    {
        Item i;
        i.text = text;
        i.right = right;
        i.id = id;
        i.enabled = enabled;
        return i;
    };
    Item rule;
    rule.kind = Item::Kind::separator;
    const juce::String ellipsis(juce::CharPointer_UTF8("\xe2\x80\xa6"));
    const bool learnable = byPlace || parameterId.isNotEmpty();
    coolsynth::panel::Menu::Column column;
    // Enter value… names its click (WP15 bundle 6), as Reset names the double-click
   #if JUCE_MAC
    const juce::String typeClick("Cmd-click");
   #else
    const juce::String typeClick("Ctrl-click");
   #endif
    column.items = { row(knobRowReset, coolsynth::panel::knobMenuWords::reset(), coolsynth::panel::knobMenuWords::resetClick(), parameter != nullptr),
                     row(knobRowType, coolsynth::panel::knobMenuWords::enterValue(), typeClick, control->canType()) };
    // an idle knob's menu starts with its step where one action does it (WP26 pick 2 A): "Turn on Arp", "Choose a sound
    // for B…", a rule after it; none where the step needs a choice ("lower Mix")
    coolsynth::ui::Idle idle;
    if (auto* shown = dynamic_cast<coolsynth::controls::Knob*>(&near); shown != nullptr && shown->idle() && parameterId.isNotEmpty())
        idle = model.idleOf(parameterId);
    if (idle.action.isNotEmpty())
        column.items.insert(column.items.begin(), { row(knobRowWake, idle.action), rule });
    // a macro's knob on the Play strip: Rename… (WP15 E16), as Surge XT and Phase Plant rename a macro from its menu
    int macro = -1;
    if (parameterId.startsWith("macro") && parameterId.length() == 6 && ! panelBoard->rack().placeOf(*knob).has_value())
        macro = juce::jlimit(-1, coolsynth::synth::v3::macroCount - 1, static_cast<int>(parameterId.getLastCharacter() - '1'));
    if (macro >= 0)
    {
        auto rename = row(knobRowRename, "Rename" + ellipsis);
        rename.name = "rename";
        column.items.push_back(std::move(rename));
        // a pinned knob's own menu (WP31): "Unpin Cutoff" between rules
        if (model.knobKind(macro + 1) == coolsynth::ui::InterfaceModel::KnobKind::pin)
        {
            auto unpin = row(knobRowUnpin, "Unpin " + model.knobName(macro + 1));
            unpin.name = "unpin";
            column.items.push_back(rule);
            column.items.push_back(std::move(unpin));
        }
        // a real macro's Clear (after 0.11.0), in its own group: the place emptied, Free with its "+" (the slot menu's
        // word for emptying a place)
        if (model.knobKind(macro + 1) == coolsynth::ui::InterfaceModel::KnobKind::macro)
        {
            auto clear = row(knobRowClear, "Clear");
            clear.name = "clear";
            column.items.push_back(rule);
            column.items.push_back(std::move(clear));
        }
    }
    // Modulate with › (WP12 "Making a routing without a mouse"), on a rack's knob or bar a source can reach: the source
    // strip's groups, then the macros by their names, a rule between; ticked when it moves the knob already, left out
    // when it cannot reach it; with the layer's slots in use, its rows dim under the notice's words
    auto& rack = panelBoard->rack();
    const int modLayer = rack.layer();
    if (parameterId.isNotEmpty() && rack.placeOf(*knob).has_value())
    {
        using Reach = coolsynth::ui::ModRoutings::Reach;
        namespace src = coolsynth::panel::sources;
        auto& routings = rack.routings();
        std::vector<std::vector<int>> groups(4);
        for (const auto& s : src::all())
            groups[static_cast<std::size_t>(s.family == src::Family::envelope ? 0 : s.family == src::Family::lfo ? 1 : 2)].push_back(s.id);
        for (int m = 0; m < coolsynth::synth::v3::macroCount; ++m)
            groups[3].push_back(static_cast<int>(coolsynth::synth::v3::macroSource(m)));
        std::vector<Item> sourcesRows;
        juce::String fullWords;
        // each group named for a screen reader as the Matrix's Source menu heads its columns (0.9.6, TODO 57)
        const std::array<const char*, 4> groupNames { "Envelopes", "LFOs and random", "Playing", "Macros" };
        for (std::size_t g = 0; g < groups.size(); ++g)
        {
            const auto& group = groups[g];
            std::vector<Item> found;
            for (const int source : group)
            {
                const auto reach = routings.reach(modLayer, source, parameterId);
                if (reach == Reach::cannot)
                    continue;
                auto r = row(knobRowModFirst + source, routings.sourceName(modLayer, source), {}, reach != Reach::full);
                r.ticked = reach == Reach::already;
                r.group = groupNames[g];
                if (reach == Reach::full && fullWords.isEmpty())
                    fullWords = rack.dragWordsOver(source, knob);
                found.push_back(std::move(r));
            }
            if (found.empty())
                continue;
            if (! sourcesRows.empty())
                sourcesRows.push_back(rule);
            for (auto& r : found)
                sourcesRows.push_back(std::move(r));
        }
        if (! sourcesRows.empty())
        {
            if (fullWords.isNotEmpty()) // the slots in use: said above the dim rows, itself dim
                sourcesRows.insert(sourcesRows.begin(), { row(0, fullWords.trimCharactersAtEnd("."), {}, false), rule });
            auto modulate = row(knobRowModulate, "Modulate with");
            modulate.children = std::move(sourcesRows);
            column.items.push_back(std::move(modulate));
        }
    }
    // Remove modulation (0.25.1, D619), right under Modulate with as Serum 2's knob menu keeps its sources and removes
    // together: with one modulation a plain row that removes it, its source and amount at the right; with several, its
    // rows, each source with its amount, then All; greyed with none. The engine's fixed connections are not listed.
    std::vector<coolsynth::ui::RoutingRow> removable;
    if (parameterId.isNotEmpty() && rack.placeOf(*knob).has_value())
    {
        auto& routings = rack.routings();
        for (const auto& r : routings.movers(parameterId))
            if (r.kind != coolsynth::ui::RoutingRow::Kind::builtIn)
                removable.push_back(r);
        const auto wordsOf = [&removable, &routings](std::size_t i)
        {
            const auto& r = removable[i];
            auto words = routings.sourceName(r.layer, r.source);
            // a master effect's setting moved by both layers' same source: "LFO 1 (A)", "LFO 1 (B)"
            for (std::size_t j = 0; j < removable.size(); ++j)
                if (j != i && removable[j].source == r.source && removable[j].layer != r.layer)
                    words << (r.layer == 1 ? " (B)" : " (A)");
            return words;
        };
        const bool offered = column.items.back().id == knobRowModulate;
        if (removable.size() == 1)
            column.items.push_back(row(knobRowRemoveFirst, "Remove modulation", wordsOf(0) + " " + coolsynth::panel::Rack::amountWords(removable[0].amount)));
        else if (removable.size() >= 2)
        {
            auto remove = row(knobRowRemoveModulation, "Remove modulation");
            for (std::size_t i = 0; i < removable.size(); ++i)
                remove.children.push_back(row(knobRowRemoveFirst + static_cast<int>(i), wordsOf(i), coolsynth::panel::Rack::amountWords(removable[i].amount)));
            remove.children.push_back(rule);
            remove.children.push_back(row(knobRowRemoveAll, "All"));
            column.items.push_back(std::move(remove));
        }
        else if (offered)
            column.items.push_back(row(knobRowRemoveModulation, "Remove modulation", {}, false));
    }
    // Pin to knob › (WP31, Fork 1 A): on every setting with a knob but the eight themselves, the Matrix's amounts and
    // "Scaled by"; its eight rows by what each knob holds now, then "Unpin from knob N" while it is pinned
    int pinnedOn = 0;
    if (macro < 0 && parameterId.isNotEmpty() && synth.canPin(parameterId))
    {
        pinnedOn = model.pinnedKnobOf(parameterId);
        auto pin = row(knobRowPin, coolsynth::panel::knobMenuWords::pin());
        pin.name = "pin";
        for (int k = 1; k <= coolsynth::synth::v3::macroCount; ++k)
        {
            auto r = row(knobRowPinFirst + k - 1, model.pinRowWords(k, parameterId)); // "pinned here ✓" picks nothing
            r.name = juce::String(k);
            pin.children.push_back(std::move(r));
        }
        column.items.push_back(std::move(pin));
        if (pinnedOn > 0)
        {
            auto unpin = row(knobRowUnpin, coolsynth::panel::knobMenuWords::unpinFrom(pinnedOn));
            unpin.name = "unpin";
            column.items.push_back(std::move(unpin));
        }
    }
    for (auto& r : std::vector<Item> { rule,
                                       row(knobRowLearn, "MIDI learn", mapped.has_value() ? mappingWords(*mapped) : juce::String(), learnable),
                                       row(knobRowForget, "Remove MIDI mapping", {}, mapped.has_value()), row(knobRowSetup, "MIDI controller setup" + ellipsis), rule,
                                       // Lock through sound changes (WP11 bundle 3, D447): "Unlock" while locked
                                       row(knobRowLock, coolsynth::panel::knobMenuWords::lock(parameterId.isNotEmpty() && synth.isLocked(parameterId)), {}, parameterId.isNotEmpty()) })
        column.items.push_back(std::move(r));
    if (parameter != nullptr)
        if (auto hosts = hostRows(*parameter); ! hosts.empty())
        {
            // K16 (0.9.6, as drawn): two dim lines over the DAW's own rows, the name the DAW lists and what its lane
            // follows: a slot's value follows the slot whatever type it holds, every other setting itself
            namespace pv3 = coolsynth::parameters::v3;
            // the slot's place without its layer: "Filter 2" from "A Filter 2", "Master Effect 1" as it is
            const auto hostPlace = pv3::hostPlaceOf(parameterId);
            const auto slotPlace = hostPlace.startsWith("A ") || hostPlace.startsWith("B ") ? hostPlace.substring(2) : hostPlace;
            const auto follows = dynamic_cast<const pv3::GenericSlotParameter*>(parameter) != nullptr
                                     ? "Automation follows " + slotPlace + ", whatever type it holds"
                                     : juce::String("Automation follows this setting");
            hosts.insert(hosts.begin(), { row(0, "In your DAW: " + parameter->getName(128), {}, false), row(0, follows, {}, false), rule });
            auto host = row(knobRowHost, "Host");
            host.children = std::move(hosts);
            column.items.push_back(std::move(host));
        }
    coolsynth::panel::Menu::Spec spec;
    spec.head = head;
    spec.columns.push_back(std::move(column));
    // its name in the map (D443): the knob's, then ".menu", its rows by their words
    if (const auto name = panelBoard->map().nameOf(*knob); name.isNotEmpty())
        spec.mapName = name + ".menu";

    // the setting's name for the notices of a pin (WP31): a card knob's own, a strip knob's pinned setting's
    const auto pinnedName = macro >= 0 ? model.knobName(macro + 1) : control->settingName();
    juce::Component::SafePointer<PanelEditor> self(this);
    juce::Component::SafePointer<juce::Component> safeKnob(knob);
    const auto controlOf = [](juce::Component* c) { return dynamic_cast<coolsynth::controls::SettingControl*>(c); };
    const auto label = control->settingName();
    panelBoard->menu().show(std::move(spec), *knob, [self, safeKnob, controlOf, byPlace, place, parameterId, label, head, modLayer, removable, macro, idle, pinnedOn, pinnedName](int chosen)
    {
        if (self == nullptr || chosen == 0)
            return;
        auto& setup = cm::ControllerSetup::instance();
        auto changed = setup.map();
        switch (chosen)
        {
            case knobRowWake:
                self->wake(idle);
                return;
            case knobRowReset:
                if (auto* c = controlOf(safeKnob.getComponent()))
                    c->reset();
                self->panelBoard->catchUp();
                return;
            case knobRowType:
                if (auto* c = controlOf(safeKnob.getComponent()))
                    c->startTyping();
                return;
            case knobRowRename:
                if (safeKnob != nullptr && macro >= 0)
                    self->renameMacro(macro, *safeKnob);
                return;
            case knobRowUnpin:
            {
                // one undo step (WP31): "Cutoff unpinned from knob 1 · Undo brings it back"
                const int knob = macro >= 0 ? macro + 1 : pinnedOn;
                if (knob <= 0)
                    return;
                self->synth.unpinKnob(knob - 1);
                self->panelBoard->setNotice(coolsynth::panel::undoNotice::of(pinnedName + " unpinned from knob " + juce::String(knob)), 4000);
                self->panelBoard->catchUp();
                return;
            }
            case knobRowClear:
                if (macro >= 0)
                    (void) self->clearMacro(macro + 1);
                return;
            case knobRowLearn:
                self->learn(static_cast<int>(byPlace ? place : cm::Place::knob1), byPlace ? juce::String() : parameterId, label);
                return;
            case knobRowForget:
                if (byPlace)
                    changed.forget(place);
                else
                    changed.forget(parameterId);
                break;
            case knobRowSetup: self->showControllerSetup(false); return;
            case knobRowLock:
            {
                const bool lock = ! self->synth.isLocked(parameterId);
                self->synth.setLocked(parameterId, lock);
                self->panelBoard->setNotice(head + (lock ? ": locked, it keeps its value when a sound loads" : ": unlocked"), 4000);
                self->panelBoard->catchUp();
                return;
            }
            case knobRowRemoveAll:
                (void) self->panelBoard->rack().removeModulations(removable); // one undo step, its notice (WP15 E13)
                self->panelBoard->catchUp();
                return;
            default:
                if (chosen >= knobRowPinFirst && chosen < knobRowPinFirst + coolsynth::synth::v3::macroCount)
                {
                    // one undo step that replaces whatever the knob held (WP31, Part 11 A)
                    const int knob = chosen - knobRowPinFirst + 1;
                    if (knob != pinnedOn)
                    {
                        self->synth.pinToKnob(parameterId, knob - 1);
                        self->panelBoard->setNotice(pinnedName + " pinned to knob " + juce::String(knob), 4000);
                    }
                    self->panelBoard->catchUp();
                    return;
                }
                if (chosen >= knobRowRemoveFirst && chosen < knobRowModFirst)
                {
                    if (const auto i = static_cast<std::size_t>(chosen - knobRowRemoveFirst); i < removable.size())
                        (void) self->panelBoard->rack().removeModulations({ removable[i] });
                    self->panelBoard->catchUp();
                    return;
                }
                if (chosen >= knobRowModFirst)
                {
                    // as a drop (WP12): 25 %, one undo step, the box beside the knob with the focus on the new amount
                    if (safeKnob == nullptr)
                        return;
                    const int source = chosen - knobRowModFirst;
                    auto& rack = self->panelBoard->rack();
                    (void) rack.modulateWith(safeKnob.getComponent(), modLayer, source);
                    rack.box().focusOn(source);
                    self->panelBoard->catchUp();
                    return;
                }
                if (chosen >= knobRowHostFirst && chosen - knobRowHostFirst < static_cast<int>(self->hostActions.size()))
                    if (const auto action = self->hostActions[static_cast<std::size_t>(chosen - knobRowHostFirst)])
                        action();
                return;
        }
        // one undo step (0.9.3); a place a removed setting had taken its control from has it back (K5)
        self->synth.performUndoableControllerEdit("Remove MIDI mapping " + label, [&setup, &changed] { setup.setMap(std::move(changed)); });
        self->panelBoard->setNotice("MIDI mapping removed.", 2500);
    });
}

bool PanelEditor::wake(const coolsynth::ui::Idle& idle)
{
    if (idle.action.isEmpty())
        return false;
    if (idle.chooseSoundFor >= 0)
    {
        auto& browser = panelBoard->browser();
        browser.show();
        if (browser.tab() == coolsynth::panel::Browser::Tab::samples)
            browser.chooseTab(coolsynth::panel::Browser::Tab::sounds);
        model.setLoadTarget(idle.chooseSoundFor); // after opening: Load into that layer
        panelBoard->catchUp();
        return true;
    }
    const bool done = model.wake(idle);
    panelBoard->catchUp();
    return done;
}

juce::String PanelEditor::clearMacro(int knob)
{
    // a macro's Clear (after 0.11.0): its routings in both layers and the master's effect routes gone, every "scaled by"
    // naming it set back to None, its plain name and its value 0; one undo step "Clear Swirl", the notice with Undo. An
    // armed or selected macro ends that state; its MIDI mapping and its lock stay with the place.
    if (knob < 1 || knob > coolsynth::synth::v3::macroCount || model.knobKind(knob) != coolsynth::ui::InterfaceModel::KnobKind::macro)
        return {};
    const auto name = model.knobName(knob);
    (void) panelBoard->endArm();
    if (panelBoard->selectedMacro() == knob)
        (void) panelBoard->endMacroSelection();
    auto& routings = panelBoard->rack().routings();
    const int source = static_cast<int>(coolsynth::synth::v3::macroSource(knob - 1));
    int removed = 0, scalings = 0;
    synth.clearMacro(knob - 1, "Clear " + name, [&] { removed = routings.clearSource(source, scalings); });
    const int count = removed + scalings;
    const auto words = "Cleared " + name + (count > 0 ? ": " + juce::String(count) + (count == 1 ? " modulation" : " modulations") + " removed" : juce::String());
    panelBoard->catchUp();
    panelBoard->setNotice(coolsynth::panel::undoNotice::of(words), 8000);
    return words;
}

void PanelEditor::renameMacro(int macro, juce::Component& knob)
{
    // The Rename box of the sound list's rows (D427), for a macro (WP15 E16): under the knob's name, its name selected to
    // type over; a Free one starts from "Macro N". An empty name, or the plain one, gives the plain name back.
    auto* k = dynamic_cast<coolsynth::controls::Knob*>(&knob);
    if (k == nullptr || ! juce::isPositiveAndBelow(macro, coolsynth::synth::v3::macroCount))
        return;
    const auto plain = "Macro " + juce::String(macro + 1);
    const auto own = synth.macroNames()[static_cast<std::size_t>(macro)];
    const auto start = own.isNotEmpty() ? own : k->name == "Free" ? plain : k->name;
    auto& board = *panelBoard;
    const auto under = board.getLocalArea(k, k->getLocalBounds()).toFloat();
    coolsynth::panel::SmallBox::Rename actions;
    actions.subject = "macro";
    actions.allowEmpty = true;
    actions.maxLength = 12; // a name under its knob runs no further than the knobs beside it (78 apart)
    juce::Component::SafePointer<PanelEditor> self(this);
    actions.rename = [self, macro, plain](const juce::String& name, bool)
    {
        if (self == nullptr)
            return false;
        self->synth.renameMacro(macro, name == plain ? juce::String() : name);
        self->panelBoard->setNotice(name.isEmpty() || name == plain ? plain + ": its plain name back" : plain + " renamed " + name, 4000);
        self->panelBoard->catchUp();
        return true;
    };
    board.smallBox().showRenameAt(start, { std::round(under.getX()), std::round(under.getBottom() + 4.0f) }, std::move(actions));
}

std::vector<coolsynth::panel::Menu::Item> PanelEditor::hostRows(juce::RangedAudioParameter& parameter)
{
    // The host's own rows for the setting (WP11): JUCE's HostProvidedContextMenu, which the VST3 wrapper and
    // clap-juce-extensions give (https://docs.juce.com/master/structHostProvidedContextMenu.html); none in the app. A
    // host's submenus come flat, their names before their rows ("Automation › Show"), as the kit's menus nest one deep.
    using Item = coolsynth::panel::Menu::Item;
    hostActions.clear();
    juce::PopupMenu menu;
    if (hostMenuForTesting)
        menu = hostMenuForTesting(parameter);
    else if (auto* context = getHostContext())
        if (const auto found = context->getContextMenuForParameter(&parameter))
            menu = found->getEquivalentPopupMenu();
    std::vector<Item> out;
    const juce::String arrow(juce::CharPointer_UTF8(" \xe2\x80\xba "));
    std::function<void(const juce::PopupMenu&, const juce::String&)> add = [&](const juce::PopupMenu& from, const juce::String& prefix)
    {
        for (juce::PopupMenu::MenuItemIterator it(from); it.next();)
        {
            const auto& item = it.getItem();
            if (item.isSeparator)
            {
                if (! out.empty() && out.back().kind != Item::Kind::separator)
                {
                    Item rule;
                    rule.kind = Item::Kind::separator;
                    out.push_back(rule);
                }
                continue;
            }
            if (item.isSectionHeader)
                continue;
            if (item.subMenu != nullptr)
            {
                add(*item.subMenu, prefix + item.text + arrow);
                continue;
            }
            Item row;
            row.text = prefix + item.text;
            row.enabled = item.isEnabled && item.action != nullptr;
            row.ticked = item.isTicked;
            row.lens = item.isTicked;
            row.id = knobRowHostFirst + static_cast<int>(hostActions.size());
            hostActions.push_back(item.action);
            out.push_back(row);
        }
    };
    add(menu, {});
    while (! out.empty() && out.back().kind == Item::Kind::separator)
        out.pop_back();
    return out;
}

bool PanelEditor::openMenuUnderPointer()
{
    // Shift+F10 and the Menu key (WP11, D447): the menu of the control under the pointer, as a right click there would
    // open it, until package 12 gives the keys a focus (Microsoft's rule: the focused control's)
    juce::Component* c = panelBoard->pointedAt();
    if (c == nullptr)
    {
        auto source = juce::Desktop::getInstance().getMainMouseSource();
        c = source.getComponentUnderMouse();
    }
    return openMenuOf(c);
}

bool PanelEditor::openMenuOf(juce::Component* c)
{
    if (c == nullptr || ! panelBoard->isParentOf(c))
        return false;
    if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(c); knob != nullptr && knob->onMenu)
    {
        knob->onMenu();
        return true;
    }
    // any other control with a right-click menu: the right click itself, at its middle
    auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto at = c->getLocalBounds().getCentre().toFloat();
    const auto now = juce::Time::getCurrentTime();
    const juce::ModifierKeys right(juce::ModifierKeys::rightButtonModifier);
    const juce::MouseEvent press(source, at, right, juce::MouseInputSource::defaultPressure, 0.0f, 0.0f, 0.0f, 0.0f, c, c, now, at, now, 1, false);
    c->mouseDown(press);
    if (auto* safe = juce::Component::SafePointer<juce::Component>(c).getComponent())
        safe->mouseUp(press);
    return true;
}

bool PanelEditor::keyStateChanged(bool isKeyDown)
{
    namespace focus = coolsynth::panel::focus;
    // The computer keys (0.9.5): every key going down or up reads which of their places are down. A key of theirs never
    // shows the focus mark: playing is not walking the panel.
    bool playing = false;
    focus::spaceIsHold() = computerKeysPlay();
    if (computerKeysPlay())
    {
        auto& typing = panelBoard->typing();
        (void) typing.readKeys(computerKeysMayStart());
        playing = isKeyDown && ! typing.placesDown().empty(); // a key of theirs down, or its repeat
    }
    // U5 (WP15): a setting clicked with the mouse shows no mark; the first key on it only shows it
    coolsynth::controls::keyOnlyShowsMark() = false;
    if (isKeyDown && ! playing)
    {
        auto* f = focus::current();
        coolsynth::controls::keyOnlyShowsMark() = ! focus::cameByKeys() && f != nullptr && isParentOf(f) && ! panelBoard->menu().showing()
                                                   && (dynamic_cast<coolsynth::controls::Knob*>(f) != nullptr
                                                       || dynamic_cast<coolsynth::panel::Matrix::AmountBar*>(f) != nullptr);
    }
    // the Menu key (VK_APPS) reaches JUCE's window only as a key going down, never as a key press (JUCE forum,
    // https://forum.juce.com/t/context-menu-key-in-keypress/32012): read here, once a press
    if (isKeyDown && ! playing)
        focus::noteKeys(); // a key: the focus mark may show again (WP12)
    else if (isKeyDown)
        focus::countKey(); // 0.35.0 (D672): a played key too ends the pop-up hint
    const bool down = isKeyDown && juce::KeyPress::isKeyCurrentlyDown(menuKeyCode);
    const bool fresh = down && ! menuKeyHeld;
    menuKeyHeld = down;
    if (fresh && ! panelBoard->menu().showing())
        return openMenuForKeys();
    if (isKeyDown)
        panelBoard->placeFocusMark();
    return false;
}

void PanelEditor::learn(int placeNumber, const juce::String& parameterId, const juce::String& settingLabel)
{
    // Listens for the next control moved, for a place or, with a parameter, for that setting.
    namespace cm = coolsynth::midi;
    const auto place = static_cast<cm::Place>(placeNumber);
    cancelLearning();
    const bool press = parameterId.isEmpty() && cm::isButtonPlace(place);
    // WP11: the knob's own name ("MIDI learn Brightness"), else the controller's place
    (void) panelBoard->endPick(); // MIDI learn ends pick mode (0.11.0, WP34 bundle 4)
    (void) panelBoard->endArm(); // and an armed macro (WP35)
    const auto what = settingLabel.isNotEmpty() ? settingLabel : cm::placeName(place);
    const auto escape = juce::String(juce::CharPointer_UTF8(" \xc2\xb7 Esc: cancel"));
    panelBoard->setNotice("MIDI learn " + what + ": " + (press ? "press a pad or button" : "turn a knob right, then left")
                              + escape, 0);
    learningHere = true;
    model.setLearnTarget(parameterId); // the knob waiting: an amber ring and a Learn tag (WP27 pick 3 A)
    juce::Component::SafePointer<PanelEditor> self(this);
    learnToken = cm::ControllerSetup::instance().learn(
        &synth.getControllerInput(),
        press ? cm::ControllerSetup::Expect::press : cm::ControllerSetup::Expect::turn,
        [self, place, parameterId, what](const cm::ControllerSetup::Heard& h)
        {
            if (self == nullptr)
                return;
            self->learningHere = false;
            self->model.setLearnTarget({});
            auto& setup = cm::ControllerSetup::instance();
            auto changed = setup.map();
            if (changed.name.isEmpty())
                changed.name = "Your controller";
            if (h.button && (parameterId.isNotEmpty() || ! cm::isButtonPlace(place)))
            {
                self->panelBoard->setNotice(what + " needs a knob, not a button. Right-click to retry.", 6000);
                return;
            }
            if (parameterId.isNotEmpty())
                changed.link(parameterId, h.control, h.encoding);
            else
                changed.link(place, h.control, h.encoding);
            // one undo step (0.9.3): Ctrl+Z gives the mapping back as it was
            self->synth.performUndoableControllerEdit("MIDI learn " + what, [&setup, &changed] { setup.setMap(std::move(changed)); });
            // WP11 (D403): "Brightness: CC 74 ch 1", "(relative)" for an endless knob (a knob and a fader look alike)
            self->panelBoard->setNotice(what + ": " + shortControl(h.control)
                                            + (! h.button && h.encoding != cm::Encoding::absolute ? juce::String(" (relative)") : juce::String()), 6000);
        },
        [self, what](const juce::String& progress)
        {
            if (self != nullptr)
                self->panelBoard->setNotice(learnProgressWords(progress, what), 0);
        });
}

// ---- For the MCP server (D227): the panel as text, a click by name, a picture of one part -------------------------

juce::String PanelEditor::describeForMcp(bool withNames)
{
    panelBoard->catchUp();
    auto& board = *panelBoard;
    juce::StringArray out;
    const auto& view = synth.getViewState();
    static const char* const tabWords[] { "Layer A", "Layer B", "the Matrix" };
    // 0.25.0 (D604): the four views of the bar's switch, each shown or hidden
    const auto tabNow = juce::String(tabWords[juce::jlimit(0, 2, view.tab)])
                        + (view.tab == 2 ? (view.matrixAsGrid ? " as a grid" : " as a list") : juce::String());
    const auto views = "views: Controls " + juce::String(view.macrosOpen ? "shown" : "hidden") + ", Play " + (view.playOpen ? "shown" : "hidden")
                       // "the lid open" stays in the words while the Editor shows: scripts and HostNamesTests read it
                       + ", Synth " + (view.lidOpen ? "shown on " + tabNow + " (the lid open)" : "hidden (the bar's tab " + tabNow + ")") + ", Keys "
                       + (view.keysFolded ? "hidden" : "shown") + " (view.controls, view.play, view.editor, view.keys)";
    out.add("CoolSynth's panel: " + juce::String(designWidth) + " x " + juce::String(designHeight()) + " design pixels, " + views + ", "
            + (synth.panelTheme() == 1 ? "ice" : "fresh") + (synth.panelValueMarks() ? "" : ", no value marks on knobs") + ".");
    const bool prefsShown = panelBoard->prefs().showing();
    if (prefsShown || panelBoard->controllerCard().showing())
        out.add("A card covers the panel: " + juce::String(prefsShown ? "Preferences" : "the controller setup")
                + " (its names are prefs.* or controller.close below; click 'escape' closes it; the panel below is as follows).");
    if (prefsShown)
        out.add("  Not clicked through here: Audio and MIDI settings, Reset sound, MCP server On and Off "
                "(they open windows or cut this connection).");
    if (panelBoard->saveSound().showing())
        out.add("SAVE SOUND (over the panel; its names are saveSound.*, click 'escape' cancels it): " + panelBoard->saveSound().says());
    if (panelBoard->browser().showing())
        out.add("BROWSER (over the panel; its names are browser.*, click 'escape' closes it; the panel below is as follows): "
                + panelBoard->browser().says());
    // the locked settings (WP11 bundle 3): each by its host name and id
    if (const auto locked = synth.lockedSettings(); ! locked.isEmpty())
    {
        juce::StringArray names;
        for (const auto& id : locked)
            if (const auto name = model.lockedName(id); name.isNotEmpty())
                names.add(name + " (" + id + ")");
        out.add("LOCKED through sound changes: " + names.joinIntoString(", ") + ".");
    }
    out.add("PLAY STRIP: " + board.playStrip().says());
    out.add("  the chain: " + board.playStrip().pictureSays());
    out.add("  " + board.playStrip().scopeSays());
    out.add("  the pinned row: " + juce::String(view.macrosOpen ? "shown under the bar (Controls; its button: view.controls)"
                                                                : "hidden (Controls; its button: view.controls)"));
    // D604: the sound list is a popup under the sound's name (sound.name opens it, sound.list is its state)
    out.add("SOUND LIST: " + board.soundList().says().trimStart());
    // WP27's read_screen repair: the tabs' Solo and Muted, in every view (the tabs are the bar's)
    const int solo = model.soloLayer();
    out.add("BAR: the tab " + board.editor().says()
            + (solo >= 0 ? "; Solo on layer " + juce::String(solo == 1 ? "B" : "A") + ", Muted on layer " + juce::String(solo == 1 ? "A" : "B")
                         : juce::String("; no layer soloed or muted")));
    if (view.playOpen)
    {
        out.add("PLAY: " + board.arpBox().says()); // the Arp and Chord lanes (WP30, D604)
        // 0.34.0 (D665): the Layer lane under the Play lanes (the Voices lane's heir), with two layers; one layer's settings
        // are the strip's low row
        if (board.rack().layerLane().isVisible())
            out.add("LAYER: " + board.rack().layerLane().says());
        else
            out.add("LAYER: one layer, its settings in the strip's low row (row.*; row.more opens them all)");
    }
    if (view.lidOpen)
    {
        // the card the controller's knobs follow, outlined
        if (view.tab == 2)
        {
            out.add("MATRIX: " + board.matrix().says().trimStart());
            out.add("MODULATION: " + board.rack().modulationSays()); // 0.22.0 (D591): under the Matrix list
        }
        else
        {
            const auto followed = model.controllerCard();
            const bool outlined = model.controllerSetUp() && ! followed.none() && followed.layer == view.tab;
            // D522: the Voices card is no card on the panel (WP38: its settings are the Play view's Voices lane): nothing outlined
            out.add("RACK: " + board.rack().says() // WP06: each card with its type and its four values
                    + (outlined && followed.voices ? "; no card outlined (the controller's knobs hold " + model.cardWhere(followed) + ": the Play view's Voices lane, Mode, Voices, Glide, Bend)"
                       : outlined ? "; outlined in ink: " + model.panelWhere(followed) + ", the card the controller's knobs follow" // names (0.11.0, WP34 bundle 3)
                                  : juce::String("; no card outlined")));
        }
    }
    if (board.rack().dragOn()) // WP09: a source in the air, what it is over and what lights for it
        out.add("DRAG: " + board.rack().dragSays());
    if (const auto outline = board.rack().outlineSays(); outline.isNotEmpty()) // WP15 E14: what the hovered source moves
        out.add("OUTLINE: " + outline);
    if (const auto ring = board.rack().knobMarksSays(); ring.isNotEmpty()) // WP36: the spans shown and the dashed tracks
        out.add("ONE RING: " + ring);
    // after 0.11.0: a macro clicked, what it moves outlined until a click elsewhere or Esc, and the ways rung
    if (const auto selected = board.selectedMacroSays(); selected.isNotEmpty())
        out.add(selected);
    if (const auto armed = board.armedSays(); armed.isNotEmpty()) // WP35: an armed macro, its rings and what it moves
        out.add(armed);
    out.add("HINT LINE: " + board.hintLine().says() + " (" + board.hintLine().saysWhat() + ")"); // which words stand (WP27)
    // 0.35.0 (D672): the pop-up hint at the pointer, its switch the hint line's "?" (hint.popups)
    out.add("HINT POP-UP: " + juce::String(synth.getViewState().popupHints ? "on" : "off") + ", " + board.hintPopup().says());
    if (! view.keysFolded)
        out.add("KEYS: " + board.keysRow().says());
    if (synth.isApp() && ! inHost())
        out.add("COMPUTER KEYS: " + computerKeysSay()); // 0.9.5: the computer keyboard as piano keys
    out.add("FOCUS: " + focusSays()); // WP12: where the keys are
    // WP12: what was said through the screen reader, the last eight lines with their time
    if (const auto said = board.announcer().recent(8); said.isEmpty())
        out.add("SAID: nothing yet");
    else
    {
        out.add("SAID (the last " + juce::String(said.size()) + ", oldest first):");
        for (const auto& line : said)
            out.add("  " + line);
    }
    if (! withNames)
    {
        // after a click: what the panel says, without the list of every name (some 4000 tokens with the Matrix open)
        out.add("(read_screen lists every name)");
        return out.joinIntoString("\n");
    }
    out.add("NAMES (for click; screenshot takes them too, and 'x,y,w,h' in the design's pixels):");
    const auto shownNow = [&board](const juce::Component* c)
    {
        for (auto* at = c; at != nullptr && at != &board; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return true;
    };
    for (const auto& e : board.map().all())
    {
        const auto kind = kindOf(e.component);
        auto value = e.valueText ? e.valueText() : juce::String();
        // a knob MIDI learn waits for (WP29 bundle 5): every knob's line says so, a card's own words or not
        if (const auto* k = dynamic_cast<const coolsynth::controls::Knob*>(e.component); k != nullptr && k->learning() && ! value.contains("learning"))
            value << ", learning (MIDI learn waits for a control: the amber ring and the Learn tag)";
        // a name whose part is not on the panel now (the sound list under an open lid, the Matrix on a layer's tab)
        const bool away = ! shownNow(e.component) && ! value.contains("not in view") && ! value.contains("scrolled out of view");
        out.add("  " + e.name + ": " + (kind.isNotEmpty() && ! value.startsWith(kind) ? kind + (value.isNotEmpty() ? ", " : "") : juce::String()) + value
                + (away ? " (not shown now)" : ""));
    }
    out.add("  (a knob takes a value from 0 to 1 with click, set as one drag; so does a routing's matrix.row.N.amount, 0.5 its "
            "middle, none, and a grid knob's matrix.cell.* name; matrix.row.N.source, .via and .curve, and the knob's box's matrix.box.via and "
            ".curve, take a choice by its name; a row, a grid knob (it opens its box), an empty socket (it adds the routing at +25 %), a "
            "tab, a fold (matrix.fixed.A), a button or a view (view.controls, view.play, view.editor, view.keys) is clicked; on a layer's tab a card's .knob.N and .bar.N and the box's "
            "box.row.N.amount take a value, a card's .type a type by name, and a card, its .grow (.arrow, .more), .shrink, .clear, .knob.N.name, a row's "
            "rack.A.sources, .filters, .effects and box.close, box.matrix, box.reset are clicked; a knob's .ring.1 and .ring.2 (its two "
            "largest modulations) are read and pictured, its .count (\"+2\", the rest) is clicked and opens its box as its name does; with Play shown the Arp and Chord "
            "lanes' arp.rate and the other arp.* knobs, chord.type and chord.strum take a value, and play.arp, arp.on, arp.latch, "
            "arp.rhythm (Euclid), chord.learn, chord.on and arp.layers.a, .b and .ab are clicked; in the browser browser.search and in Save sound saveSound.name take "
            "their text as a choice, saveSound.kind a kind by name, and the rest of browser.* and saveSound.* are clicked)");
    out.add("SECOND NAMES: layer.A, layer.B: Home on that layer, its rooms and sounds in the sound list; chain.A.<code>, "
            "chain.B.<code> (G1, P2, E1, L1, I3, F2) not on the chain (a slot switched off or empty): that slot of the sound for "
            "the MiniLab's knobs and the panel tool; volumeFx, volume: the faders fader.effects (FX Mix), fader.volume (the layers' "
            "faders fader.layerA, fader.layerB are each layer's Level, pA.mix.level and pB.mix.level)");
    const auto device = model.deviceScreen();
    out.add("MINILAB DISPLAY: \"" + device.line1 + "\" / \"" + device.line2 + "\"");
    {
        // WP11 bundle 5: the controller found, the card and page its knobs follow, each knob's setting, a learn listening
        namespace cm = coolsynth::midi;
        const auto& setup = cm::ControllerSetup::instance();
        const auto& mapping = setup.map();
        juce::String who = setup.origin() == cm::ControllerSetup::Origin::none ? juce::String("none set up")
                         : mapping.name + (setup.origin() == cm::ControllerSetup::Origin::found ? " (detected)" : " (this computer's mapping)");
        if (model.hardwareConnected())
            who << ", the MiniLab 3 on its driver";
        juce::StringArray knobs;
        for (int k = 1; k <= coolsynth::ui::InterfaceModel::knobsPerPage; ++k)
        {
            const auto knobView = model.controllerKnob(k);
            // its idle reason and step, as the panel's knob says them (WP26 C8)
            knobs.add("knob " + juce::String(k) + " " + (knobView.active ? knobView.name + " = " + knobView.value : juce::String("nothing"))
                      + (knobView.active && knobView.idle ? " (idle: " + knobView.why + (knobView.step.isNotEmpty() ? ", " + knobView.step : juce::String()) + ")"
                                                          : juce::String()));
        }
        // the faders only where the controller has them (WP26 C19), each with its idle reason
        juce::StringArray faders;
        static const char* const faderWords[] { "Layer A", "Layer B", "FX Mix", "Volume" }; // WP37; 0.34.0 (D664): FX Mix
        namespace pids = coolsynth::parameters::ids;
        // 0.34.0 (D664): the layers' faders are each layer's Level
        static const char* const faderIds[] { pids::layerVolumeA, pids::layerVolumeB, pids::volumeFx, pids::volumeMaster };
        for (int f = 0; f < 4; ++f)
            if (model.controllerHasFader(f + 1))
            {
                const auto idle = model.idleOf(faderIds[f]);
                faders.add(juce::String(faderWords[f]) + (idle.idle() ? " (idle: " + idle.words() + ")" : juce::String()));
            }
        out.add("CONTROLLER: " + who + "; its knobs follow " + model.panelWhere(model.controllerCard()) + ", page "
                + juce::String(model.controllerPageIndex() + 1) + " of " + juce::String(juce::jmax(1, model.controllerPageCount())) + ": "
                + knobs.joinIntoString(", ") + (faders.isEmpty() ? juce::String("; no faders") : "; faders " + faders.joinIntoString(", "))
                + (setup.isLearning() ? "; a learn is listening for a control"
                                            + (model.learnTargetId().isNotEmpty() ? juce::String(" for ") + model.learnTargetId() + ", its knob ringed in amber and tagged Learn"
                                                                                  : juce::String())
                                      : juce::String()));
        // K10, K11 (0.9.2): the marks drawn on the Play strip's knobs, free macros' hand-off, the learned single settings
        // (each marked on its knob wherever it shows), the pads
        juce::StringArray learned;
        for (const auto& s : mapping.settings)
        {
            const auto marks = model.controllerBadgesOf(s.parameterId);
            learned.add((marks.isEmpty() ? s.control.describe() : marks[marks.size() - 1]) + " " + s.parameterId);
        }
        out.add("CONTROLLER MARKS: " + (model.controllerSetUp() ? juce::String("shown") : juce::String("hidden, no controller connected"))
                + "; on the Play strip: " + panelBoard->playStrip().controllerMarksSay()
                + "; learned settings: " + (learned.isEmpty() ? juce::String("none") : learned.joinIntoString(", "))
                + "; pads: not used");
    }
    {
        // WP31: what each of the eight knobs is, and the pin badges on the settings' own knobs
        juce::StringArray eight;
        for (int k = 1; k <= coolsynth::synth::v3::macroCount; ++k)
        {
            using Kind = coolsynth::ui::InterfaceModel::KnobKind;
            const auto kind = model.knobKind(k);
            auto* target = model.knobTarget(k);
            const juce::String kindWord = kind == Kind::pin ? "pin" : kind == Kind::defaultPin ? "default" : kind == Kind::macro ? "macro" : "free";
            eight.add("knob " + juce::String(k) + " " + model.knobName(k) + " (" + kindWord
                      + (target != nullptr ? " " + target->getParameterID() : juce::String())
                      + (model.knobTag(k).isNotEmpty() ? ", " + model.knobTag(k) : juce::String()) + ")"
                      + (target != nullptr ? " = " + target->getCurrentValueAsText() : juce::String()));
        }
        const auto badges = panelBoard->pinBadgesShown();
        out.add("PINNED: " + eight.joinIntoString(", ") + "; pin badges: " + (badges.isEmpty() ? juce::String("none") : badges.joinIntoString(", ")));
        // WP33: what the pointer's pinned knob rings, "hover ring: knob 1 and A · P1 Ladder · Cutoff"
        if (const auto& ring = panelBoard->hoverRingsShown(); ring.isNotEmpty())
            out.add(ring);
        // 0.11.0 (WP34 bundle 4): pick mode, "pick mode: knob 3 (Esc cancels), 42 settings ringed: card.A.P1.knob.1, ..."
        if (const auto pick = panelBoard->pickSays(); pick.isNotEmpty())
            out.add(pick);
    }
    return out.joinIntoString("\n");
}

juce::String PanelEditor::focusSays()
{
    namespace focus = coolsynth::panel::focus;
    auto* f = focus::current();
    if (f == nullptr || (f != this && ! isParentOf(f)))
        return "nothing on the panel (the keys go to the host or another window; Tab starts at the first control)";
    if (f == this || f == panelBoard.get())
        return "the panel itself (the sound list's keys work; Tab goes to the first control)";
    // an open menu (WP12): its name and the lit row, as a screen reader hears them
    if (auto& menu = panelBoard->menu(); f == &menu && menu.showing())
    {
        const auto& spec = menu.spec();
        auto* lit = menu.litPart();
        return "the menu " + (spec.mapName.isNotEmpty() ? spec.mapName : juce::String("(no name)"))
               + (spec.head.isNotEmpty() ? " \"" + spec.head + "\"" : juce::String()) + ", "
               + (lit != nullptr ? "lit: " + coolsynth::panel::AccessTree::line(coolsynth::panel::AccessTree::elementOf(*lit)).trim()
                                 : juce::String("no row lit (Down lights the first)"));
    }
    auto& map = panelBoard->map();
    juce::String name = map.nameOf(*f);
    if (name.isEmpty())
        for (auto* at = f->getParentComponent(); at != nullptr && at != panelBoard.get() && name.isEmpty(); at = at->getParentComponent())
            if (const auto parent = map.nameOf(*at); parent.isNotEmpty())
                name = "inside " + parent;
    if (name.isEmpty())
        name = "(no name)";
    return name + ": " + coolsynth::panel::AccessTree::line(coolsynth::panel::AccessTree::elementOf(*f)).trim()
           + (panelBoard->focusMark().isVisible() ? "; the mark round it" : "; no mark (a mouse press moved or followed it)");
}

bool PanelEditor::pressMenuKey() { return ! panelBoard->menu().showing() && openMenuForKeys(); }

bool PanelEditor::openMenuForKeys()
{
    // WP12 (Microsoft's rule): the menu of the control with the keys' focus, beside it; with the editor's own focus, the
    // menu under the pointer as package 11 built it
    namespace focus = coolsynth::panel::focus;
    using coolsynth::panel::AccessTree;
    auto* f = focus::current();
    const bool control = f != nullptr && f != this && f != panelBoard.get() && panelBoard->isParentOf(f)
                         && dynamic_cast<coolsynth::panel::Section*>(f) == nullptr && focus::shownWithin(f, panelBoard.get());
    if (! control)
        return openMenuUnderPointer();
    // its own showMenu first (a list row's menu, a step's); a knob's menu; a list row without one has none (a right
    // click there goes back a level); else a right click at its middle, as the mouse would
    const auto element = AccessTree::elementOf(*f);
    if (element.actions.contains("showMenu") && element.role != juce::AccessibilityRole::comboBox && ! element.state.isExpandable())
        return AccessTree::act(*f, juce::AccessibilityActionType::showMenu);
    if (element.role == juce::AccessibilityRole::listItem)
        return false;
    return openMenuOf(f);
}

juce::String PanelEditor::accessForMcp(const juce::String& name)
{
    panelBoard->catchUp();
    juce::Component* root = this;
    if (name.isNotEmpty())
    {
        root = panelBoard->map().find(name);
        if (root == nullptr)
            return "Nothing called '" + name + "'; read_screen lists the names.";
    }
    const coolsynth::panel::AccessTree tree(*root);
    const auto& all = tree.elements();
    return (name.isEmpty() ? juce::String("The panel") : name) + " as a screen reader gets it, " + juce::String(static_cast<int>(all.size()))
           + " elements (role \"name\" = \"value\" [range] {states} <actions> (description)):\n" + tree.print();
}

juce::String PanelEditor::keysForMcp(const juce::StringArray& keys, const juce::String& from)
{
    namespace focus = coolsynth::panel::focus;
    panelBoard->catchUp();
    juce::StringArray out;
    if (from.isNotEmpty())
    {
        auto* start = panelBoard->map().find(from);
        if (start == nullptr || ! focus::shownWithin(start, panelBoard.get()))
            return "Nothing called '" + from + "' in view to start from; read_screen lists the names.";
        focus::moveTo(*start, focus::How::keys);
        panelBoard->placeFocusMark();
        out.add("From " + from + ": " + focusSays());
    }
    coolsynth::panel::KeyRouter router(*this, [this] { return pressMenuKey(); });
    for (const auto& k : keys)
    {
        if (k.trim().isEmpty())
            continue;
        if (! k.trim().equalsIgnoreCase("menu") && ! coolsynth::panel::KeyRouter::parse(k).has_value())
            return out.joinIntoString("\n") + (out.isEmpty() ? "" : "\n") + "Not a key: '" + k + "' (Tab, Shift+Tab, F6, Return, Space, Escape, Up, "
                   "Page Down, Home, End, Delete, Shift+F10, Menu, Ctrl+Z, a letter).";
        (void) router.press(k);
        panelBoard->catchUp();
        out.add(k.trim() + ": " + focusSays());
    }
    return out.joinIntoString("\n");
}

juce::String PanelEditor::hoverForMcp(const juce::String& name)
{
    // the pointer resting on a part (WP15 E14): the hint line's words, and what a chip, a macro's name or the modulator
    // row outlines; "nothing" moves it off
    panelBoard->catchUp();
    auto& board = *panelBoard;
    if (name.isEmpty() || name == "nothing")
    {
        board.pointAt(nullptr);
        board.catchUp();
        return "The pointer rests on nothing. The hint line: " + board.hintLine().says();
    }
    auto* part = board.map().find(name);
    bool shown = part != nullptr;
    for (auto* at = part; at != nullptr && at != &board; at = at->getParentComponent())
        shown = shown && at->isVisible();
    if (! shown)
        return "Nothing called '" + name + "' shows to hover; read_screen lists the parts by name.";
    board.pointAt(part);
    board.catchUp();
    frameNow();
    const auto outline = board.rack().outlineSays();
    juce::String reach; // WP36: a knob under the pointer shows the reach of its modulations together
    if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(part))
        for (const auto& span : knob->spansShown())
            reach << (reach.isEmpty() ? ". Its reach shown: " : ", ") << juce::String(juce::roundToInt(juce::jmin(span.from, span.to) * 100.0f)) << " to "
                  << juce::String(juce::roundToInt(juce::jmax(span.from, span.to) * 100.0f)) << " % of its travel";
    return "Hovered " + name + ". The hint line: " + board.hintLine().says() + reach + (outline.isEmpty() ? juce::String() : ". OUTLINE: " + outline);
}

juce::String PanelEditor::dragForMcp(const juce::String& from, const juce::String& onto, bool drop, std::optional<double> amount)
{
    panelBoard->catchUp();
    auto& rack = panelBoard->rack();
    rack.cancelDrag();
    // a Matrix grid's socket dragged up or down to an amount (0.9.6): the routing made and turned in one move, as the
    // mouse does it, a knob's 180 px the whole travel
    if (from.startsWith("matrix.cell."))
    {
        auto* socket = panelBoard->map().find(from);
        if (socket == nullptr || ! socket->isVisible() || dynamic_cast<coolsynth::controls::Knob*>(socket) != nullptr)
            return "Nothing called '" + from + "' to drag: an empty socket of the Matrix grid (matrix.cell.<source>.<destination>), as read_screen lists them.";
        if (! amount.has_value())
            return "Not dragged: " + from + " takes an amount, -1 to 1 (0.25 is +25 %).";
        const float a = juce::jlimit(-1.0f, 1.0f, static_cast<float>(*amount));
        const juce::Point<float> at { 22.0f, 22.0f };
        const auto event = [&](juce::Point<float> p, juce::ModifierKeys mods, bool dragged)
        {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), p, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, socket, socket, now, at,
                                    now, 1, dragged);
        };
        const auto left = juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier);
        const float way = a < 0.0f ? 1.0f : -1.0f; // up is more
        socket->mouseDown(event(at, left, false));
        socket->mouseDrag(event(at.translated(0.0f, 4.0f * way), left, true)); // past the 3 px that start it
        socket->mouseDrag(event(at.translated(0.0f, -a * coolsynth::controls::Knob::dragPixels * 0.5f), left, true));
        socket->mouseUp(event(at.translated(0.0f, -a * coolsynth::controls::Knob::dragPixels * 0.5f), {}, true));
        panelBoard->catchUp();
        frameNow();
        if (dynamic_cast<coolsynth::controls::Knob*>(panelBoard->map().find(from)) == nullptr)
            return "Not dragged: " + from + ": " + panelBoard->hintLine().noticeNow();
        return "Dragged " + from + " to " + juce::String(juce::roundToInt(a * 100.0f)) + " %: a knob there now, one undo step.";
    }
    // WP36: the span a selected or armed source shows on a knob, dragged to an amount (one undo step; 0 removes it)
    if (from.endsWith(".span"))
    {
        const auto knobName = from.dropLastCharacters(5);
        auto* knob = dynamic_cast<coolsynth::controls::Knob*>(panelBoard->map().find(knobName));
        if (knob == nullptr)
            return "Nothing called '" + knobName + "' to drag a span on; read_screen's ONE RING line names the knobs showing one.";
        // the source whose span it shows; else the armed or selected macro's (its span shows from the next frame)
        int source = knob->spansShown().empty() ? 0 : knob->sourceShown();
        if (source <= 0 && panelBoard->armedMacro() > 0)
            source = static_cast<int>(coolsynth::synth::v3::macroSource(panelBoard->armedMacro() - 1));
        if (source <= 0 && panelBoard->selectedMacro() > 0)
            source = static_cast<int>(coolsynth::synth::v3::macroSource(panelBoard->selectedMacro() - 1));
        if (source <= 0)
            return "Not dragged: " + knobName + " shows no span; select or arm a source first (a macro's click, its handle's click).";
        if (! amount.has_value())
            return "Not dragged: " + from + " takes an amount, -1 to 1 (0.25 is +25 %).";
        int ring = -1;
        for (int i = 0; i < static_cast<int>(knob->rings.size()) && ring < 0; ++i)
            if (knob->rings[static_cast<std::size_t>(i)].source == source)
                ring = i;
        juce::String said;
        if (ring < 0 || ! rack.setRingFromOutside(*knob, ring, static_cast<float>(*amount), said))
            return "Not dragged: " + from + ": " + (said.isNotEmpty() ? said : juce::String("its source does not move it")) + ".";
        panelBoard->catchUp();
        frameNow();
        return "Dragged " + from + " to " + said + (std::abs(*amount) < 0.005 ? " (let go at 0: the modulation removed, Undo brings it back)" : juce::String()) + ".";
    }
    // shown on the board, whether or not the window is on the screen (a test's is not)
    const auto shownOnBoard = [this](const juce::Component* c)
    {
        for (auto* at = c; at != nullptr && at != panelBoard.get(); at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    };
    auto* start = panelBoard->map().find(from);
    // a card by its head onto another card of its lane (WP29): the two slots swapped, one undo step
    if (from.startsWith("card.") && from.endsWith(".drag"))
    {
        if (start == nullptr || ! shownOnBoard(start) || ! rack.startCardDrag(*start))
            return "Nothing called '" + from + "' to drag: a card's head (card.A.G2.drag), as read_screen lists them.";
        juce::Point<float> tip { 2.0f, 2.0f };
        if (onto.isNotEmpty() && onto != "nothing")
        {
            // 0.35.0: a card of the lane takes the held card's place there; .before and .after name the gap on that side
            const bool before = onto.endsWith(".before"), after = onto.endsWith(".after");
            const auto cardName = before ? onto.dropLastCharacters(7) : after ? onto.dropLastCharacters(6) : onto;
            auto* target = panelBoard->map().find(cardName);
            if (target == nullptr || ! shownOnBoard(target))
            {
                rack.cancelDrag();
                return "Nothing called '" + onto + "' to drop onto; a card (card.A.G1, its place), its gap card.A.G1.before or .after, or 'nothing'.";
            }
            tip = panelBoard->getLocalArea(target, target->getLocalBounds()).toFloat().getCentre();
            if (before || after)
            {
                const auto gapAt = rack.gapTip(*target, after);
                if (! gapAt.has_value())
                {
                    rack.cancelDrag();
                    return "Not dropped: " + cardName + " is not a card of the held card's lane.";
                }
                tip = *gapAt;
            }
        }
        rack.moveDrag(tip);
        panelBoard->hintDrag();
        if (! drop)
        {
            frameNow();
            return "In the air: " + rack.dragSays() + ". The hint line: " + rack.dragLine();
        }
        const auto said = rack.dropDrag(tip);
        panelBoard->hintDrag();
        panelBoard->catchUp();
        frameNow();
        return "Dragged " + from + " onto " + (onto.isEmpty() ? juce::String("nothing") : onto) + ": " + said;
    }
    // a free knob's "+" dragged onto a setting (0.11.0, WP34 bundle 4, q1 C): "macro.3" or "macro.3.pick" while knob 3 is
    // free; a drop on a pinnable setting pins it there, one undo step
    if (from.startsWith("macro.") && ! from.endsWith(".name") && ! from.endsWith(".handle"))
    {
        const auto rest = from.fromFirstOccurrenceOf("macro.", false, false);
        const int knob = rest.getIntValue();
        if (knob >= 1 && knob <= 8 && (rest == juce::String(knob) || rest == juce::String(knob) + ".pick")
            && model.knobKind(knob) == coolsynth::ui::InterfaceModel::KnobKind::free)
        {
            auto* place = panelBoard->map().find("macro." + juce::String(knob) + ".pick");
            if (place == nullptr || ! shownOnBoard(place))
                return "Not dragged: knob " + juce::String(knob) + "'s free place does not show (the Pinned strip hidden: click pinned).";
            juce::Point<float> tip { 2.0f, 2.0f };
            if (onto.isNotEmpty() && onto != "nothing")
            {
                auto* target = panelBoard->map().find(onto);
                if (target == nullptr || ! shownOnBoard(target))
                    return "Nothing called '" + onto + "' to drop onto; a setting's knob, bar or word, or 'nothing'.";
                if (auto* knobThere = dynamic_cast<coolsynth::controls::Knob*>(target))
                    tip = panelBoard->getLocalPoint(knobThere, knobThere->centre());
                else
                    tip = panelBoard->getLocalArea(target, target->getLocalBounds()).toFloat().getCentre();
            }
            (void) panelBoard->endArm();
            (void) panelBoard->endPick();
            rack.startPinDrag(knob, *place);
            rack.moveDrag(tip);
            panelBoard->hintDrag();
            if (! drop)
            {
                frameNow();
                return "In the air: " + rack.dragSays() + ". The hint line: " + rack.dragLine();
            }
            const auto said = rack.dropDrag(tip);
            panelBoard->hintDrag();
            panelBoard->catchUp();
            frameNow();
            return "Dragged " + from + " onto " + (onto.isEmpty() ? juce::String("nothing") : onto) + ": " + said;
        }
    }
    int source = 0;
    if (from.startsWith("source."))
        if (const auto* s = coolsynth::panel::sources::find(from.fromFirstOccurrenceOf("source.", false, false)))
            source = s->id;
    if (from.startsWith("macro.") && (from.endsWith(".name") || from.endsWith(".handle")))
    {
        const int macro = from.fromFirstOccurrenceOf("macro.", false, false).getIntValue();
        if (macro >= 1 && macro <= 8)
            source = static_cast<int>(coolsynth::synth::v3::macroSource(macro - 1));
        // q14 A: the handle's drag opens a closed lid first, as the mouse's does
        if (source != 0 && from.endsWith(".handle") && start != nullptr && start->isVisible())
        {
            (void) panelBoard->endArm(); // WP35: the handle's drag assigns one knob, the armed state ended first
            panelBoard->openLidForDrag();
            frameNow();
        }
    }
    if (start == nullptr || source == 0 || ! shownOnBoard(start))
        return "Nothing called '" + from + "' to drag: a chip (source.env2, on a layer's tab) or a macro's handle or name (macro.1.handle, macro.1.name); read_screen lists them.";
    // the pointer's tip: the middle of the knob's travel or of the bar; "nothing": over the Play strip's empty top left
    juce::Point<float> tip { 2.0f, 2.0f };
    if (onto.isNotEmpty() && onto != "nothing")
    {
        auto* target = panelBoard->map().find(onto);
        if (target == nullptr || ! shownOnBoard(target))
            return "Nothing called '" + onto + "' to drop onto; a knob's or a bar's name, or 'nothing'.";
        if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(target))
            tip = panelBoard->getLocalPoint(knob, knob->centre());
        else
            tip = panelBoard->getLocalArea(target, target->getLocalBounds()).toFloat().getCentre();
    }
    rack.startDrag(source, *start);
    rack.moveDrag(tip);
    panelBoard->hintDrag();
    if (! drop)
    {
        frameNow();
        return "In the air: " + rack.dragSays() + ". The hint line: " + rack.dragLine();
    }
    const auto said = rack.dropDrag(tip);
    panelBoard->hintDrag();
    panelBoard->catchUp();
    frameNow();
    return "Dragged " + from + " onto " + (onto.isEmpty() ? juce::String("nothing") : onto) + ": " + said;
}

void PanelEditor::bringListRowIntoView(const juce::String& name)
{
    // 0.25.0 (D604): on a short window the sound list's popup shows fewer rows and scrolls; a row asked for by name
    // ("list.row.N", "list.row.N.menu" and its menu's rows) is brought into the display's view first, as the wheel would
    if (! panelBoard->soundListOpen() || ! name.startsWith("list.row."))
        return;
    const int row = name.fromFirstOccurrenceOf("list.row.", false, false).getIntValue();
    if (row > 0)
    {
        panelBoard->soundList().showRow(row - 1);
        panelBoard->catchUp();
    }
}

juce::String PanelEditor::clickForMcp(const juce::String& name, std::optional<double> value, const juce::String& choice)
{
    panelBoard->catchUp();
    bringListRowIntoView(name.trim());
    if (auto* part = panelBoard->map().find(name); part != nullptr && panelBoard->isParentOf(part))
        panelBoard->noteListClick(part); // as the mouse's click: the list's arrows follow it (U5)
    const auto clicked = [&](const juce::String& extra = {})
    {
        panelBoard->catchUp();
        return "Clicked " + name + extra + ".";
    };
    // 0.11.0 (WP34 bundle 4): in pick mode a click is the pick's, as the mouse's reaches its cover: a setting pinned, one
    // that cannot be pinned refused, anything else only ends it; the layer tabs, the lid, the side tabs, the free places,
    // the menus and the dialogs work as ever
    if (panelBoard->pickingKnob() > 0 && name != "escape" && name != "shiftF10" && name != "menuKey" && name != "ctrlC" && name != "ctrlV")
    {
        auto* part = panelBoard->map().find(name);
        if (part != nullptr ? ! panelBoard->pickPasses(part) : name.startsWith("chain."))
        {
            const auto said = panelBoard->pickClick(part);
            return clicked(said.isEmpty() ? juce::String(" (pick mode ended)") : " (" + said + ")");
        }
    }
    // WP35: a macro's handle clicked arms it (again ends it), answered with what is ringed
    if (name.startsWith("macro.") && name.endsWith(".handle") && ! value.has_value() && choice.isEmpty())
    {
        const int knob = name.fromFirstOccurrenceOf("macro.", false, false).getIntValue();
        const auto shown = [this](const juce::Component* c)
        {
            for (auto* at = c; at != nullptr && at != panelBoard.get(); at = at->getParentComponent())
                if (! at->isVisible())
                    return false;
            return c != nullptr;
        };
        if (auto* part = panelBoard->map().find(name); part == nullptr || ! shown(part))
            return "Nothing called '" + name + "' to click: a handle shows on a macro's place with the Macros strip open.";
        const bool was = panelBoard->armedMacro() == knob;
        (void) panelBoard->armMacro(knob);
        if (was)
            return clicked(" (no longer armed; " + panelBoard->hintLine().says() + ")");
        if (panelBoard->armedMacro() != knob)
            return clicked(" (not armed: knob " + juce::String(knob) + " is no macro)");
        const auto ringed = panelBoard->armRingedNames();
        return clicked(" (armed: " + juce::String(ringed.size()) + " ringed: " + (ringed.isEmpty() ? juce::String("none") : ringed.joinIntoString(", "))
                       + "; a click on a ringed knob with a value 0 to 1 sets the amount, 0.5 none; the choice 'remove' removes; 'escape' ends it)");
    }
    // WP35: while a macro is armed a click is the armed state's, as the mouse's reaches its cover: a setting with a value
    // sets the amount, 'remove' removes, one that cannot take it says why, anything else only ends it; the layer tabs,
    // the lid, the side tabs and arrows, the chain's chips, the handles, the menus and the dialogs work as ever
    if (panelBoard->armedMacro() > 0 && name != "escape" && name != "shiftF10" && name != "menuKey" && name != "ctrlC" && name != "ctrlV")
    {
        auto* part = panelBoard->map().find(name);
        if (part != nullptr ? ! panelBoard->armPasses(part) : name.startsWith("chain."))
        {
            juce::Component* control = nullptr;
            if (part != nullptr && panelBoard->armSettingOf(part, control) != nullptr && control != nullptr)
            {
                if (choice.trim().equalsIgnoreCase("remove"))
                    return clicked(" (" + panelBoard->armRemove(control) + ")");
                if (value.has_value())
                {
                    const float amount = static_cast<float>(juce::jlimit(0.0, 1.0, *value) * 2.0 - 1.0);
                    const auto said = panelBoard->armSet(control, amount);
                    return clicked(" (" + (said.isNotEmpty() ? said : panelBoard->hintLine().says()) + ")");
                }
                const auto why = panelBoard->armPress(control);
                return clicked(why.isNotEmpty() ? " (" + why + ")"
                                                : juce::String(" (armed: nothing set; give a value 0 to 1, 0.5 none, or the choice 'remove')"));
            }
            (void) panelBoard->armPress(part);
            return clicked(" (no longer armed; " + panelBoard->hintLine().says() + ")");
        }
    }
    // a selected macro (after 0.11.0) goes with a click elsewhere, as the mouse's press on the board lets it go; a click
    // on a macro's knob or name keeps it (that macro's click selects it); the keys' names keep it, Escape ends it
    if (panelBoard->selectedMacro() > 0 && panelBoard->armedMacro() <= 0)
        if (auto* part = panelBoard->map().find(name);
            (part != nullptr && ! panelBoard->playStrip().isMacroPart(part)) || (part == nullptr && name.startsWith("chain.")))
            (void) panelBoard->endMacroSelection();
    // 0.33.0 (D661): a picture that edits (card.A.AMP.opened.picture, card.A.P1.picture, modrow.picture, lfo.picture) or
    // one of its parts (".point.attack", ".bend.2", ".handle", ".add", ".step"): its handle moved as one drag, one undo
    // step; the picture alone opens a card's big screen as the mouse's click; Amp EG's and EG's card pictures too
    {
        juce::String at = name.trim(), partName;
        for (int i = 0; i < 4 && at.isNotEmpty(); ++i)
        {
            if (auto* editor = dynamic_cast<coolsynth::panel::pictureEdit::Editor*>(panelBoard->map().find(at)))
            {
                const auto said = editor->actForMcp(partName, value, choice);
                panelBoard->catchUp();
                return clicked(" (" + said + ")");
            }
            if (! at.containsChar('.'))
                break;
            partName = at.fromLastOccurrenceOf(".", false, false) + (partName.isEmpty() ? juce::String() : "." + partName);
            at = at.upToLastOccurrenceOf(".", false, false);
        }
        if (name.endsWith(".picture") && panelBoard->rack().clickEnvelopePicture(name.upToLastOccurrenceOf(".", false, false)))
            return clicked(" (its big screen opened)");
        if (auto& lfo = panelBoard->rack().lfoScreen(); name == "lfo.grid" && lfo.isOpen() && (value.has_value() || choice.isNotEmpty()))
        {
            lfo.setGrid(value.has_value() ? juce::roundToInt(*value) : choice.getIntValue());
            return clicked(" (the grid " + juce::String(lfo.grid()) + " steps a cycle)");
        }
    }
    // WP16: a knob or a ring of the grid clicked selects its routing (the knob's box opens); the box's Scaled by and
    // Curve take a choice by name as a row's do
    if (name.startsWith("matrix.cell.") && ! value.has_value())
    {
        auto& matrix = panelBoard->matrix();
        if (const int line = matrix.lineOfCell(panelBoard->map().find(name)); line >= 0)
        {
            matrix.select(line);
            return clicked(matrix.boxOpen() ? juce::String(" (selected: its box open, matrix.box)") : juce::String(" (selected)"));
        }
        // an empty socket (after 0.11.0): a click adds nothing and says how, as the mouse's single click; the choice
        // "double-click" adds at +25 % as the mouse's double-click (one undo step)
        auto* part = panelBoard->map().find(name);
        if (const int cell = matrix.socketCellOf(part); cell >= 0)
        {
            if (choice.trim().equalsIgnoreCase("double-click"))
                return clicked(matrix.doubleClickSocket(part) ? juce::String(" (double-click: a routing added at +25 %, one undo step)")
                                                              : " (double-click: nothing added; " + panelBoard->hintLine().says() + ")");
            (void) matrix.saySocketClick(cell);
            return clicked(" (nothing added: " + matrix.socketClickWords(cell) + ")");
        }
    }
    if ((name == "matrix.box.via" || name == "matrix.box.curve") && choice.isNotEmpty())
    {
        using Matrix = coolsynth::panel::Matrix;
        auto& matrix = panelBoard->matrix();
        juce::String error;
        if (! matrix.boxOpen())
            return "Not set: the knob's box is closed; click a knob of the grid first.";
        if (! matrix.choose(matrix.selection(), name.endsWith(".via") ? Matrix::Menu::via : Matrix::Menu::curve, choice, error))
            return "Not set: " + name + ": " + error + ".";
        return clicked(" to " + choice.trim());
    }
    // A routing's parts (WP05, D378): its row comes into view first; its amount takes a value, its source, "scaled by"
    // and its curve a choice by name. A knob of the grid takes a value as its row's amount does.
    if (name.startsWith("matrix.row.") || (name.startsWith("matrix.cell.") && value.has_value()))
    {
        using Matrix = coolsynth::panel::Matrix;
        auto& matrix = panelBoard->matrix();
        const bool cell = name.startsWith("matrix.cell.");
        const auto rest = name.fromFirstOccurrenceOf("matrix.row.", false, false);
        const auto part = cell ? juce::String("amount") : rest.fromFirstOccurrenceOf(".", false, false);
        const int line = cell ? matrix.lineOfCell(panelBoard->map().find(name)) : matrix.lineAt(rest.upToFirstOccurrenceOf(".", false, false).getIntValue() - 1);
        if (panelBoard->map().find(name) == nullptr || line < 0)
            return "Nothing called '" + name + "' to click; read_screen lists the names.";
        matrix.bringIntoView(line);
        juce::String error;
        if (part == "amount")
        {
            if (! value.has_value())
                return "Not set: " + name + " is an amount; give it a value from 0 to 1 of its bar (0.5 is none).";
            if (! matrix.setAmountFromOutside(line, static_cast<float>(*value), error))
                return "Not set: " + name + ": " + error + ".";
            return clicked(" to " + juce::String(*value, 3) + " (" + matrix.amountText(line) + ")");
        }
        if (part == "source" || part == "via" || part == "curve" || part == "target")
        {
            // 0.22.0: "target", the fixed Env 2 row's (the EG card's Target)
            const auto menu = part == "source" ? Matrix::Menu::source : part == "via" ? Matrix::Menu::via : part == "target" ? Matrix::Menu::target : Matrix::Menu::curve;
            if (choice.isEmpty())
                return "Not set: " + name + " takes a choice by name, one of: " + matrix.choicesFor(line, menu).joinIntoString(", ") + ".";
            if (! matrix.choose(line, menu, choice, error))
                return "Not set: " + name + ": " + error + ".";
            return clicked(" to " + choice.trim());
        }
    }
    // The second names the listening pass uses (D227): what they meant, as far as it is there in this package
    if (name == "layer.A" || name == "layer.B")
    {
        // the old layer screen's name: sounds load into that layer from now on, as its tab chosen would make them (D404)
        const int layer = name.endsWith("A") ? 0 : 1;
        panelBoard->showTab(layer);
        model.openHomeFor(layer);
        return clicked();
    }
    if (name.startsWith("chain.") && panelBoard->map().find(name) == nullptr) // a chip on the chain is clicked as the mouse does
    {
        const auto rest = name.fromFirstOccurrenceOf(".", false, false);
        const int layer = rest.startsWith("B") ? 1 : 0;
        const auto code = rest.fromFirstOccurrenceOf(".", false, false);
        for (int section = 0; section < coolsynth::ui::InterfaceModel::sectionCount; ++section)
        {
            const auto slots = model.slotsOf(section, layer);
            for (int i = 0; i < static_cast<int>(slots.size()); ++i)
                if (slots[static_cast<std::size_t>(i)].code == code)
                {
                    model.openSlot(layer, section, i);
                    return clicked();
                }
        }
        return "Nothing called '" + name + "' to click; read_screen lists the names.";
    }
    if (name == "escape") // the Escape key: closes a menu, a small box, a card, stops a learn, or goes back one level in the list
    {
        const bool box = panelBoard->menu().showing() || panelBoard->smallBox().showing() || panelBoard->saveSound().showing()
                         || panelBoard->rack().box().isOpen();
        const bool card = panelBoard->prefs().showing() || panelBoard->controllerCard().showing() || panelBoard->browser().showing();
        const bool drag = panelBoard->rack().dragOn();
        const bool taken = keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));
        return clicked(drag ? " (the drag put back, nothing added)" : box ? " (the menu or box closed)" : card ? " (the card closed)"
                       : taken ? " (back one level)" : " (nothing to close)");
    }
    if (name == "shiftF10" || name == "menuKey") // the keys that open the focused control's menu, else the pointer's (WP11, WP12)
    {
        if (! openMenuForKeys())
            return "Not clicked: nothing under the pointer has a menu.";
        return clicked(panelBoard->menu().showing() ? " (" + panelBoard->menu().spec().mapName + " open)" : juce::String());
    }
    if (name == "ctrlC" || name == "ctrlV") // Copy and Paste of the slot under the pointer, as the keys (WP11)
    {
        if (! keyPressed(juce::KeyPress(name == "ctrlC" ? 'c' : 'v', juce::ModifierKeys::commandModifier, 0)))
            return "Not clicked: no slot or modulator under the pointer.";
        return clicked(" (" + panelBoard->hintLine().says() + ")");
    }
    auto* c = panelBoard->map().find(name);
    // a control's menu by its name (WP11): "card.A.P2.knob.1.menu", "macro.3.menu", "tab.layerA.menu", as its right
    // click opens it; while open, the name is the menu's own
    // WP29: a source without a chip in the modulation lane is not there to click; "+ Add modulator" shows it
    if (c == nullptr && (name == "source.env1" || name == "source.env2"))
    {
        // WP34 (q6 A): Env 1 and Env 2 left the Modulation lane for the Amp EG and EG cards
        const auto layer = juce::String(panelBoard->rack().layer() == 1 ? "B" : "A");
        return name == "source.env1" ? "Not clicked: Env 1 is on the Amp Env card (card." + layer + ".AMPEG); a knob menu's Modulate with still picks it."
                                     : "Not clicked: Env 2 is on the Filter Env card (card." + layer + ".EG); a knob menu's Modulate with still picks it.";
    }
    if (c == nullptr && name.startsWith("source."))
        if (const auto* s = coolsynth::panel::sources::find(name.fromFirstOccurrenceOf("source.", false, false)))
            return "Not clicked: " + s->name + " is not shown: it has no chip in Layer " + juce::String(panelBoard->rack().layer() == 1 ? "B" : "A")
                   + " (not in use). Click source.add with the choice \"" + coolsynth::panel::sources::lettered(*s) + "\" to show it.";
    if (c == nullptr && name.endsWith(".menu"))
        if (openMenuOf(panelBoard->map().find(name.dropLastCharacters(5))) && panelBoard->menu().showing())
            return clicked(" (its menu open: " + panelBoard->menu().spec().mapName + ".<row>)");
    if (c == nullptr)
        return "Nothing called '" + name + "' to click; read_screen lists the names.";
    // a card's arrow that cannot go further (WP39: dimmed, it does nothing; its old names .arrow and .more as .grow)
    if (name.startsWith("card."))
        if (const auto why = panelBoard->rack().dimmedArrow(c); why.isNotEmpty())
            return "Not clicked: " + why + " (" + name.upToLastOccurrenceOf(".", false, false) + "'s " + (name.endsWith(".shrink") ? "smaller" : "bigger") + " arrow is dimmed).";
    if (auto* button = dynamic_cast<juce::Button*>(c)) // a card's button, as its click does
    {
        if (button->onClick)
            button->onClick();
        return clicked();
    }
    // WP06: a card's type, and a file a slot reads in, take a choice by its name; with none, the choices are listed
    if (auto* choosable = dynamic_cast<coolsynth::panel::Choosable*>(c);
        choosable != nullptr && (choice.isNotEmpty() || name.endsWith(".type") || dynamic_cast<coolsynth::panel::Clickable*>(c) == nullptr))
    {
        if (choice.isEmpty() && choosable->clickWithoutChoice()) // a card's sample: the browser opens as the card's (D442)
            return clicked(" (the browser opened on Samples for its card)");
        if (choice.isEmpty())
            return "Not set: " + name + " takes a choice by name, one of: " + choosable->choices().joinIntoString(", ") + ".";
        juce::String said;
        if (! choosable->choose(choice, said))
            return "Not set: " + name + ": " + said + ".";
        return clicked(" to " + said);
    }
    // WP15 bundle 6: a knob, or BALANCE, DETUNE and SPREAD, with a choice: the text typed into its box and Return pressed,
    // as Enter value… then the keys; a text that says no value is refused on the hint line, the box left open
    if (auto* control = dynamic_cast<coolsynth::controls::SettingControl*>(c); control != nullptr && choice.isNotEmpty() && ! value.has_value())
    {
        if (! control->canType())
            return "Not set: " + name + " has no number to type in.";
        if (! control->typeValue(choice))
            return "Refused: " + model.noticeText() + " (the hint line says it; the box stays open; the keys tool's Escape from " + name + " closes it).";
        return clicked(" (typed \"" + choice.trim() + "\")");
    }
    // the tempo in a host (0.9.5): the host's, only shown
    if (auto* well = dynamic_cast<coolsynth::panel::TempoWell*>(c); well != nullptr && ! well->settableNow())
        return "Not clicked: " + name + " can only be read (the host's tempo).";
    // WP06: a compact card's bar and an amount in the knob's box take a value from 0 to 1, as a knob
    if (auto* settable = dynamic_cast<coolsynth::panel::Settable*>(c))
    {
        if (! value.has_value())
            return "Not set: " + name + " takes a value from 0 to 1" + (name.startsWith("box.") ? " of its bar (0.5 is none)." : ".");
        juce::String said;
        if (! settable->setFromOutside(static_cast<float>(juce::jlimit(0.0, 1.0, *value)), said))
            return "Not set: " + name + ": " + said + ".";
        return clicked(" to " + juce::String(*value, 3) + " (" + said + ")");
    }
    // a macro's knob or name clicked (after 0.11.0): selected, what it moves outlined in its colour until a click elsewhere
    // or Esc; the answer names what is outlined and the ways rung
    if (! value.has_value() && choice.isEmpty() && panelBoard->playStrip().isMacroPart(c)
        && (name.endsWith(".name") || name.fromFirstOccurrenceOf("macro.", false, false).containsOnly("0123456789")))
    {
        const int knob = name.fromFirstOccurrenceOf("macro.", false, false).getIntValue();
        if (model.knobKind(knob) == coolsynth::ui::InterfaceModel::KnobKind::macro)
        {
            const auto said = panelBoard->selectMacro(knob);
            panelBoard->catchUp();
            return clicked(" (" + said + "; " + panelBoard->selectedMacroSays().fromFirstOccurrenceOf("; ", false, false) + ")");
        }
    }
    if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(c))
    {
        if (! knob->hasSetting())
            return "Not set: " + name + " has no setting.";
        // D604: the Arp's 14 knobs always show in the Play view; hidden with it
        if (name.startsWith("arp.") && ! panelBoard->arpBox().isVisible())
            return "Not set: " + name + " is not in view: the Play view is hidden (view.play shows it).";
        if (! value.has_value() && knob->drawsNothing && knob->onClick) // the Pinned strip's free "+" (WP31): its click
        {
            knob->onClick(); // pick mode (0.11.0, WP34 bundle 4)
            return clicked(panelBoard->pickingKnob() > 0 ? juce::String(" (a free knob: pick mode on, the next click on a setting pins it; Esc ends it)")
                                                         : juce::String(" (a free knob: pick mode ended)"));
        }
        // 0.19.0 (D582): a switch of three stops, the EG card's Target, takes a stop by its word, as the mouse's click on it
        if (! value.has_value() && knob->pill && choice.isNotEmpty() && knob->pillOptions.size() > 2)
        {
            const int stop = knob->pillOptions.indexOf(choice.trim(), true);
            if (stop < 0)
                return "Not set: " + name + " takes one of: " + knob->pillOptions.joinIntoString(", ") + ".";
            knob->setFromOutside(static_cast<float>(stop) / static_cast<float>(knob->pillOptions.size() - 1));
            return clicked(" to " + knob->valueText());
        }
        if (! value.has_value() && knob->pill) // 0.15.0: a switch's click flips it, as the mouse's
        {
            knob->flip();
            return clicked(" (flipped: " + knob->valueText() + ")");
        }
        if (! value.has_value())
            return "Not set: " + name + " is a knob; give it a value from 0 to 1.";
        knob->setFromOutside(static_cast<float>(juce::jlimit(0.0, 1.0, *value)));
        return clicked(" to " + juce::String(*value, 3) + " (" + knob->valueText() + ")");
    }
    if (auto* field = dynamic_cast<juce::TextEditor*>(c))
    {
        field->grabKeyboardFocus();
        if (choice.isNotEmpty()) // typed into it, as the keys would (the Rename box's name, WP10 chunk 6)
        {
            // its change told at once, not by JUCE's posted message, so the answer and the next call see what it did
            field->setText(choice, false);
            if (field->onTextChange)
                field->onTextChange();
            return clicked(" (it reads \"" + field->getText() + "\" now)");
        }
        return clicked(" (it has the keys now)");
    }
    if (auto* readout = dynamic_cast<coolsynth::panel::Readout*>(c); readout != nullptr && ! readout->clickable())
        return "Not clicked: " + name + " can only be read.";
    if (auto* target = dynamic_cast<coolsynth::panel::Clickable*>(c))
    {
        target->click();
        return clicked();
    }
    return "Not clicked: " + name + " can only be read.";
}

juce::Image PanelEditor::pictureForMcp(const juce::String& name, float zoom, juce::String& error)
{
    panelBoard->catchUp();
    auto& board = *panelBoard;
    juce::Rectangle<int> area;
    const auto key = name.trim();
    bringListRowIntoView(key);
    const auto inView = [&board](juce::Component* c)
    {
        for (auto* at = c; at != nullptr && at != &board; at = at->getParentComponent())
            if (! at->isVisible())
                return false;
        return c != nullptr;
    };
    if (auto* c = board.map().find(key); inView(c))
        area = board.getLocalArea(c, c->getLocalBounds());
    else
    {
        juce::StringArray parts;
        parts.addTokens(key, ",", {});
        if (parts.size() == 4)
            area = { parts[0].trim().getIntValue(), parts[1].trim().getIntValue(), parts[2].trim().getIntValue(), parts[3].trim().getIntValue() };
    }
    area = area.getIntersection(board.getLocalBounds());
    if (area.isEmpty())
    {
        error = "No part called '" + name + "' in view: a section (playStrip, editor (the bar), soundList while its popup is open, arpBox with Play shown, matrix on its tab with Editor shown, "
                "hintLine, keysRow; browser and saveSound while open), any name read_screen lists, "
                "or x,y,w,h in the " + juce::String(designWidth) + " x " + juce::String(designHeight()) + " panel.";
        return {};
    }
    return board.createComponentSnapshot(area, true, juce::jlimit(1.0f, 3.0f, zoom));
}

