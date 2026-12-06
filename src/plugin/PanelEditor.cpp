#include "PanelEditor.h"

#include "SynthAudioProcessor.h"
#include "interface/InterfaceModel.h"
#include "midi/ControllerSetup.h"
#include "parameters/ParameterIDs.h"
#include "plugin/panel/ArpBox.h"
#include "plugin/panel/Board.h"
#include "plugin/panel/Browser.h"
#include "plugin/panel/SaveSound.h"
#include "plugin/panel/Controller.h"
#include "plugin/panel/Trace.h"
#include "plugin/panel/Editor.h"
#include "plugin/panel/KeysRow.h"
#include "plugin/panel/Matrix.h"
#include "plugin/panel/Menu.h"
#include "plugin/panel/PlayStrip.h"
#include "plugin/panel/Prefs.h"
#include "plugin/panel/Rack.h"
#include "plugin/panel/SmallBox.h"
#include "plugin/panel/SoundList.h"
#include "plugin/panel/Sources.h"
#include "synth/v3/AudioWorkers.h"
#include "synth/v3/Part.h"
#include "ui/controls/Knob.h"

// ---- The editor round the board (D375, WP04) ---------------------------------------------------------------

namespace
{
    const juce::String dotWord(juce::CharPointer_UTF8(" \xc2\xb7 "));

    /** The learn menus in the panel's etched menu (D402), built as JUCE's were: a head, rows, a separator. */
    struct LearnMenu
    {
        coolsynth::panel::Menu::Spec spec { {}, false, { {} } };
        void addSectionHeader(const juce::String& text) { spec.head = text; }
        void addItem(int id, const juce::String& text) { spec.columns.front().items.push_back({ coolsynth::panel::Menu::Item::Kind::row, text, {}, id }); }
        void addSeparator() { spec.columns.front().items.push_back({ coolsynth::panel::Menu::Item::Kind::separator }); }
        void show(juce::Component& near, std::function<void(int)> picked) { coolsynth::panel::Menu::showFor(near, std::move(spec), std::move(picked)); }
    };

    /** A control as WP11 writes it: "CC 74 ch 1". */
    juce::String shortControl(const coolsynth::midi::ControlId& control) { return control.describe().replace(", channel ", " ch "); }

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
    host.learnMenu = [this](int knob, juce::Component& near) { showLearnMenu(knob, near); };
    host.learnSettingMenu = [this](const juce::String& id, const juce::String& label, juce::Component& near) { showLearnSettingMenu(id, label, near); };
    host.heightChanged = [this] { fitToDesign(); };
    host.onFrame = [this] { everyFrame(); };
    host.takeKeys = [this] { grabKeyboardFocus(); };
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
    };
    prefs.actions.valueArcs = [this](bool on)
    {
        synth.choosePanelValueMarks(on);
        panelBoard->setSkin(synth.panelTheme(), synth.panelValueMarks());
    };
    // In a DAW, the CoolSynth whose window opened last drives the MiniLab (D211).
    synth.claimMiniLab();
    setWantsKeyboardFocus(true);
    setResizable(true, true);
    shownHeight = designHeight();
    coolsynth::panel::trace("editor made, of processor " + juce::String::toHexString(reinterpret_cast<juce::pointer_sized_int>(&synth)) + ", the lid "
                            + (synth.getViewState().lidOpen ? "open" : "closed") + ", design height " + juce::String(shownHeight));
    setSize(designWidth, shownHeight);
    fitToDesign();
}

PanelEditor::~PanelEditor()
{
    coolsynth::panel::trace("editor gone, of processor " + juce::String::toHexString(reinterpret_cast<juce::pointer_sized_int>(&synth)));
    cancelLearning();
}

int PanelEditor::designHeight() const { return panelBoard != nullptr ? panelBoard->designHeight() : 614; }

int PanelEditor::screenHeight() const
{
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto* display = isOnDesktop() || getPeer() != nullptr ? displays.getDisplayForRect(getScreenBounds()) : nullptr;
    if (display == nullptr)
        display = displays.getPrimaryDisplay();
    return display != nullptr ? juce::roundToInt(display->userBounds.getHeight()) : 100000;
}

void PanelEditor::fitToDesign()
{
    // The window keeps its scale and takes the board's new height; the resize corner keeps the new shape; and the
    // height asked for is never more than the screen has: then the scale is lowered first (Live and Cubase break when
    // a plugin grows past the screen).
    const int h = designHeight();
    const double scale = shownHeight > 0 && getHeight() > 0 ? static_cast<double>(getHeight()) / shownHeight : 1.0;
    shownHeight = h;
    const int maxHeight = screenHeight();
    if (auto* limits = getConstrainer())
    {
        limits->setFixedAspectRatio(static_cast<double>(designWidth) / h);
        limits->setSizeLimits(designWidth / 2, h / 2, juce::jmax(designWidth / 2, maxHeight * designWidth / h), juce::jmax(h / 2, maxHeight));
    }
    int height = juce::roundToInt(scale * h);
    if (height > maxHeight)
        height = maxHeight;
    const int width = juce::roundToInt(static_cast<double>(height) * designWidth / h);
    coolsynth::panel::trace("fit: design height " + juce::String(h) + ", scale " + juce::String(scale, 4) + ", the screen " + juce::String(maxHeight)
                            + ", the editor is " + juce::String(getWidth()) + " x " + juce::String(getHeight()) + ", asks " + juce::String(width)
                            + " x " + juce::String(height));
    if (width != getWidth() || height != getHeight())
        setSize(width, height);
    else
        resized();
    // The app's own window follows the editor's size a moment later: then it is moved up if it grew past the screen's
    // foot (seen in the app, WP05's check: the open lid ran under the taskbar). A host places its own window.
    if (juce::JUCEApplicationBase::isStandaloneApp())
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<PanelEditor>(this)]
        {
            if (safe != nullptr)
                safe->keepOnScreen();
        });
}

void PanelEditor::keepOnScreen()
{
    auto* window = getTopLevelComponent();
    if (window == nullptr || window == this || ! window->isOnDesktop())
        return;
    const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(window->getScreenBounds());
    if (display == nullptr)
        return;
    const auto area = display->userBounds.toNearestInt();
    const auto bounds = window->getBounds();
    if (bounds.getBottom() > area.getBottom())
        window->setTopLeftPosition(bounds.getX(), juce::jmax(area.getY(), area.getBottom() - bounds.getHeight()));
}

void PanelEditor::paint(juce::Graphics& g)
{
    // round the board when a host gives a size of another shape (the board is centred in it)
    g.fillAll(panelBoard->skin().colours.desk);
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
        panelBoard->setNotice({}, 1);
    }
    // The controller's word (D211): a ready setup found, said once in this program for a while; not while a Learn listens.
    if (setup.noticeSerial() != shownSetupNotice && ! learningHere)
    {
        shownSetupNotice = setup.noticeSerial();
        panelBoard->setNotice(setup.noticeText(), 9000);
    }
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
    if (auto& box = panelBoard->saveSound(); box.showing())
    {
        box.pressCancel(); // its Replace step back to the name first, as its Cancel (D429)
        return true;
    }
    if (auto& browser = panelBoard->browser(); browser.showing())
    {
        browser.hide(); // the sound in work back from a preview (D425)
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

bool PanelEditor::keyPressed(const juce::KeyPress& key)
{
    const int code = key.getKeyCode();
    if (key == juce::KeyPress::escapeKey && closeCards())
        return true;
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
    if (key == juce::KeyPress('f', juce::ModifierKeys::commandModifier, 0)) // Ctrl+F: the search field (D373)
    {
        panelBoard->focusSearch();
        return true;
    }
    if (key == juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0))
    {
        synth.undo();
        panelBoard->catchUp();
        return true;
    }
    if (key == juce::KeyPress('y', juce::ModifierKeys::commandModifier, 0))
    {
        synth.redo();
        panelBoard->catchUp();
        return true;
    }
    // The sound list: up and down move through it, Page Up and Down five rows, Home and End to its ends, Enter loads
    // the row, Escape and Backspace go back one level (D181). The pad numbers are gone with the pads. With the lid
    // closed they work the list whatever a controller's knobs are on (D404).
    const bool list = ! synth.getViewState().lidOpen;
    // the list's cursor loads where it lands (D389, WP10 chunk 6)
    const auto turn = [&](int steps) { if (list) model.cursorBrowser(steps); else model.turnMain(steps); };
    if (code == juce::KeyPress::upKey) turn(-1);
    else if (code == juce::KeyPress::downKey) turn(1);
    else if (code == juce::KeyPress::pageUpKey) turn(-5);
    else if (code == juce::KeyPress::pageDownKey) turn(5);
    else if (code == juce::KeyPress::homeKey) turn(-10000);
    else if (code == juce::KeyPress::endKey) turn(10000);
    else if (code == juce::KeyPress::escapeKey || code == juce::KeyPress::backspaceKey) list ? model.browserBack() : model.back();
    else if (code == juce::KeyPress::returnKey) list ? model.pressBrowser() : model.pressMain();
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
    panelBoard->setNotice({}, 1);
    return true;
}

void PanelEditor::showLearnMenu(int knob, juce::Component& near)
{
    // A right click on a knob: learn a control for its place, or for the setting it shows. The new panel's knobs stand
    // where the old panel's were: the four macros knobs 1 to 4, Glide, Brightness and Space 6 to 8, Volume fader 4, and
    // Layer A, Layer B and Effects faders 1 to 3 (10 to 12, D406).
    namespace cm = coolsynth::midi;
    const auto place = knob == 9 ? cm::Place::fader4
                     : knob >= 10 && knob <= 12 ? static_cast<cm::Place>(static_cast<int>(cm::Place::fader1) + knob - 10)
                                                : cm::knobPlace(knob);
    const auto& map = cm::ControllerSetup::instance().map();
    LearnMenu menu;
    const auto* link = map.linkOf(place);
    // WP11 (D403): the knob's own name; a macro knob of 1 to 4 learns its page knob or the macro itself, the others
    // their place alone
    const auto knobLabel = near.getTitle(); // the panel knob's name ("Warmth", "Brightness")
    const bool pageKnob = place >= cm::Place::knob1 && place <= cm::Place::knob4;
    const auto pageWords = "page knob " + juce::String(static_cast<int>(place) - static_cast<int>(cm::Place::knob1) + 1);
    juce::String parameterId;
    if (pageKnob)
        if (auto* p = model.knobParameter(cm::knobOf(place)))
            parameterId = p->getParameterID();
    const auto* setting = parameterId.isNotEmpty() ? map.linkOf(parameterId) : nullptr;
    // the head names what moves the knob now: the macro's own first
    menu.addSectionHeader(knobLabel + ": " + (setting != nullptr ? shortControl(setting->control)
                                              : link != nullptr ? shortControl(link->control) : juce::String("not mapped")));
    if (pageKnob)
    {
        menu.addItem(1, "MIDI learn: " + pageWords);
        if (parameterId.isNotEmpty())
            menu.addItem(2, "MIDI learn: " + knobLabel);
        if (link != nullptr)
            menu.addItem(3, "Remove mapping: " + pageWords);
        if (setting != nullptr)
            menu.addItem(4, "Remove mapping: " + knobLabel);
    }
    else
    {
        menu.addItem(1, "MIDI learn");
        if (link != nullptr)
            menu.addItem(3, "Remove MIDI mapping");
    }
    menu.addSeparator();
    menu.addItem(9, juce::String(juce::CharPointer_UTF8("MIDI controller setup\xe2\x80\xa6")));

    juce::Component::SafePointer<PanelEditor> self(this);
    menu.show(near,
                       [self, place, parameterId, knobLabel](int chosen)
                       {
                           if (self == nullptr || chosen == 0)
                               return;
                           auto& setup = cm::ControllerSetup::instance();
                           auto changed = setup.map();
                           switch (chosen)
                           {
                               case 1: self->learn(static_cast<int>(place), {}, knobLabel); return;
                               case 2: self->learn(static_cast<int>(place), parameterId, knobLabel); return;
                               case 3: changed.forget(place); break;
                               case 4: changed.forget(parameterId); break;
                               case 9: self->showControllerSetup(false); return;
                               default: return;
                           }
                           setup.setMap(std::move(changed));
                           self->panelBoard->setNotice("MIDI mapping removed.", 2500);
                       });
}

void PanelEditor::showLearnSettingMenu(const juce::String& parameterId, const juce::String& settingLabel, juce::Component& near)
{
    // A right click on a knob that stands where no old panel's knob did (macros 5 to 8, D380): learn a control for its
    // setting, as the knobs 1 to 4 offer it beside their place, in WP11's words.
    namespace cm = coolsynth::midi;
    const auto& map = cm::ControllerSetup::instance().map();
    const auto* setting = map.linkOf(parameterId);
    LearnMenu menu;
    menu.addSectionHeader(settingLabel + ": " + (setting != nullptr ? shortControl(setting->control) : juce::String("not mapped")));
    menu.addItem(2, "MIDI learn");
    if (setting != nullptr)
        menu.addItem(4, "Remove MIDI mapping");
    menu.addSeparator();
    menu.addItem(9, juce::String(juce::CharPointer_UTF8("MIDI controller setup\xe2\x80\xa6")));

    juce::Component::SafePointer<PanelEditor> self(this);
    menu.show(near,
                       [self, parameterId, settingLabel](int chosen)
                       {
                           if (self == nullptr || chosen == 0)
                               return;
                           auto& setup = cm::ControllerSetup::instance();
                           auto changed = setup.map();
                           switch (chosen)
                           {
                               case 2: self->learn(static_cast<int>(cm::Place::knob1), parameterId, settingLabel); return;
                               case 4: changed.forget(parameterId); break;
                               case 9: self->showControllerSetup(false); return;
                               default: return;
                           }
                           setup.setMap(std::move(changed));
                           self->panelBoard->setNotice("MIDI mapping removed.", 2500);
                       });
}

void PanelEditor::learn(int placeNumber, const juce::String& parameterId, const juce::String& settingLabel)
{
    // Listens for the next control moved, for a place or, with a parameter, for that setting.
    namespace cm = coolsynth::midi;
    const auto place = static_cast<cm::Place>(placeNumber);
    cancelLearning();
    const bool press = parameterId.isEmpty() && cm::isButtonPlace(place);
    // WP11: the knob's own name ("MIDI learn Brightness"), else the controller's place
    const auto what = settingLabel.isNotEmpty() ? settingLabel : cm::placeName(place);
    const auto escape = juce::String(juce::CharPointer_UTF8(" \xc2\xb7 Esc: cancel"));
    panelBoard->setNotice("MIDI learn " + what + ": " + (press ? "press a pad or button" : "turn a knob right, then left")
                              + escape, 0);
    learningHere = true;
    juce::Component::SafePointer<PanelEditor> self(this);
    learnToken = cm::ControllerSetup::instance().learn(
        &synth.getControllerInput(),
        press ? cm::ControllerSetup::Expect::press : cm::ControllerSetup::Expect::turn,
        [self, place, parameterId, what](const cm::ControllerSetup::Heard& h)
        {
            if (self == nullptr)
                return;
            self->learningHere = false;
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
            setup.setMap(std::move(changed));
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
    const auto lid = view.lidOpen ? "the lid open on " + juce::String(tabWords[juce::jlimit(0, 2, view.tab)])
                                        + (view.tab == 2 ? (view.matrixAsGrid ? " as a grid" : " as a list") : juce::String())
                                  : juce::String("the lid closed");
    out.add("CoolSynth's panel: " + juce::String(designWidth) + " x " + juce::String(designHeight()) + " design pixels, " + lid
            + (view.keysFolded ? ", the keys folded" : "") + ", " + (synth.panelTheme() == 1 ? "silver" : "graphite")
            + (synth.panelValueMarks() ? "" : ", no value marks on knobs") + ".");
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
    out.add("PLAY STRIP: " + board.playStrip().says());
    out.add("  the live picture: " + board.playStrip().pictureSays());
    if (! view.lidOpen)
    {
        out.add("SOUND LIST: " + board.soundList().says().trimStart());
        out.add("ARP AND CHORD: " + board.arpBox().says()); // WP10 chunk 7, beside the list
    }
    else
    {
        out.add("EDITOR (the lid open): the tab " + board.editor().says());
        if (view.tab == 2)
            out.add("MATRIX: " + board.matrix().says().trimStart());
        else
            out.add("RACK: " + board.rack().says()); // WP06: each card with its type and its four values
    }
    if (board.rack().dragOn()) // WP09: a source in the air, what it is over and what lights for it
        out.add("DRAG: " + board.rack().dragSays());
    out.add("HINT LINE: " + board.hintLine().says());
    if (! view.keysFolded)
        out.add("KEYS: " + board.keysRow().says());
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
        const auto value = e.valueText ? e.valueText() : juce::String();
        // a name whose part is not on the panel now (the sound list under an open lid, the Matrix on a layer's tab)
        const bool away = ! shownNow(e.component) && ! value.contains("not in view") && ! value.contains("scrolled out of view");
        out.add("  " + e.name + ": " + (kind.isNotEmpty() && ! value.startsWith(kind) ? kind + (value.isNotEmpty() ? ", " : "") : juce::String()) + value
                + (away ? " (not shown now)" : ""));
    }
    out.add("  (a knob takes a value from 0 to 1 with click, set as one drag; so does a routing's matrix.row.N.amount, 0.5 its "
            "middle, none, and a lens's matrix.cell.* name; matrix.row.N.source, .via and .curve take a choice by its name; a row, a lens, a "
            "tab, a fold (matrix.fixed.A), a button or keys.fold is clicked; on a layer's tab a card's .knob.N and .bar.N and the box's "
            "box.row.N.amount take a value, a card's .type a type by name, and a card, its .compact, .more, .knob.N.name, a row's "
            "rack.A.sources, .filters, .effects and box.close, box.matrix, box.reset are clicked; a knob's .ring.1 and .ring.2 (its two "
            "largest modulations) are read and pictured, its .count (\"+2\", the rest) is clicked and opens its box as its name does; with the lid closed the Arp and Chord "
            "box's arp.rate and the other arp.* knobs, chord.type and chord.strum take a value, and play.arp, arp.on, arp.latch, "
            "arp.newPatterns, arp.more and chord.learn are clicked; in the browser browser.search and in Save sound saveSound.name take "
            "their text as a choice, saveSound.kind a kind by name, and the rest of browser.* and saveSound.* are clicked)");
    out.add("SECOND NAMES: layer.A, layer.B: Home on that layer, its rooms and sounds in the sound list; chain.A.<code>, "
            "chain.B.<code> (G1, P2, E1, L1, I3, F2): that slot of the sound for the MiniLab's knobs and the panel tool "
            "(nothing on this panel shows it yet)");
    const auto device = model.deviceScreen();
    out.add("MINILAB DISPLAY: \"" + device.line1 + "\" / \"" + device.line2 + "\"");
    return out.joinIntoString("\n");
}

juce::String PanelEditor::dragForMcp(const juce::String& from, const juce::String& onto, bool drop, std::optional<double> amount)
{
    panelBoard->catchUp();
    auto& rack = panelBoard->rack();
    rack.cancelDrag();
    // a knob's ring dragged to an amount (WP09, D389)
    if (from.contains(".ring."))
    {
        auto* part = panelBoard->map().find(from);
        auto* knob = part != nullptr ? dynamic_cast<coolsynth::controls::Knob*>(part->getParentComponent()) : nullptr;
        if (knob == nullptr)
            return "Nothing called '" + from + "' to drag; read_screen lists a knob's rings as <knob>.ring.1 and .ring.2.";
        if (! amount.has_value())
            return "Not dragged: " + from + " takes an amount, -1 to 1 (0.25 is +25 %).";
        juce::String said;
        const int ring = from.fromLastOccurrenceOf(".ring.", false, false).getIntValue() - 1;
        if (! rack.setRingFromOutside(*knob, ring, static_cast<float>(*amount), said))
            return "Not dragged: " + from + ": " + said + ".";
        panelBoard->catchUp();
        frameNow();
        return "Dragged " + from + " to " + said + ".";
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
    int source = 0;
    if (from.startsWith("source."))
        if (const auto* s = coolsynth::panel::sources::find(from.fromFirstOccurrenceOf("source.", false, false)))
            source = s->id;
    if (from.startsWith("macro.") && from.endsWith(".name"))
    {
        const int macro = from.fromFirstOccurrenceOf("macro.", false, false).getIntValue();
        if (macro >= 1 && macro <= 8)
            source = static_cast<int>(coolsynth::synth::v3::macroSource(macro - 1));
    }
    if (start == nullptr || source == 0 || ! shownOnBoard(start))
        return "Nothing called '" + from + "' to drag: a chip (source.env2, on a layer's tab) or a macro's name (macro.1.name); read_screen lists them.";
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

juce::String PanelEditor::clickForMcp(const juce::String& name, std::optional<double> value, const juce::String& choice)
{
    panelBoard->catchUp();
    const auto clicked = [&](const juce::String& extra = {})
    {
        panelBoard->catchUp();
        return "Clicked " + name + extra + ".";
    };
    // A routing's parts (WP05, D378): its row comes into view first; its amount takes a value, its source, "scaled by"
    // and its curve a choice by name. A lens of the grid takes a value as its row's amount does.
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
        if (part == "source" || part == "via" || part == "curve")
        {
            const auto menu = part == "source" ? Matrix::Menu::source : part == "via" ? Matrix::Menu::via : Matrix::Menu::curve;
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
    if (name.startsWith("chain."))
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
        const bool box = panelBoard->menu().showing() || panelBoard->smallBox().showing() || panelBoard->saveSound().showing();
        const bool card = panelBoard->prefs().showing() || panelBoard->controllerCard().showing() || panelBoard->browser().showing();
        const bool drag = panelBoard->rack().dragOn();
        keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));
        return clicked(drag ? " (the drag put back, nothing added)" : box ? " (the menu or box closed)" : card ? " (the card closed)" : " (back one level)");
    }
    auto* c = panelBoard->map().find(name);
    if (c == nullptr)
        return "Nothing called '" + name + "' to click; read_screen lists the names.";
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
    if (auto* knob = dynamic_cast<coolsynth::controls::Knob*>(c))
    {
        if (! knob->hasSetting())
            return "Not set: " + name + " has no setting.";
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
        error = "No part called '" + name + "' in view: a section (playStrip, soundList and arpBox with the lid closed, editor and matrix with it open, "
                "hintLine, keysRow; browser and saveSound while open), any name read_screen lists, "
                "or x,y,w,h in the " + juce::String(designWidth) + " x " + juce::String(designHeight()) + " panel.";
        return {};
    }
    return board.createComponentSnapshot(area, true, juce::jlimit(1.0f, 3.0f, zoom));
}

// ---- Options (D174) ------------------------------------------------------------------------------------

juce::String PanelEditor::cpuSummary(const SynthAudioProcessor& synth)
{
    const auto load = synth.cpuLoad();
    juce::String text = "CPU " + juce::String(juce::roundToInt(load.percent[0])) + "%, slowest block "
                        + juce::String(juce::roundToInt(100.0f * load.worstBlock)) + "%";
    if (load.threads > 1)
    {
        text << ", helpers";
        for (int t = 1; t < load.threads; ++t)
            text << " " << juce::roundToInt(load.percent[static_cast<std::size_t>(t)]);
        text << "%";
    }
    return text;
}

void PanelEditor::showOptions(SynthAudioProcessor& synth, juce::Component& target)
{
    const bool multiCore = synth.multiCore();
    const auto& workers = coolsynth::synth::v3::AudioWorkers::instance();
    juce::PopupMenu menu;
    menu.addItem(9, "Save sound...");
    menu.addSeparator();
    if (synth.showAudioSettings)
    {
        menu.addItem(1, "Audio and MIDI settings...");
        menu.addSeparator();
    }
    menu.addSectionHeader("Multi-core");
    menu.addItem(2, "Auto: sounds that overlap play on several cores", true, multiCore);
    menu.addItem(3, "Off: everything on the audio thread", true, ! multiCore);
    menu.addSeparator();
    menu.addSectionHeader("Velocity curve");
    const int curve = synth.velocityCurve();
    menu.addItem(6, "Soft: a light touch plays loud", true, curve == SynthAudioProcessor::softCurve);
    menu.addItem(7, "Normal: as played", true, curve == SynthAudioProcessor::normalCurve);
    menu.addItem(8, "Hard: loud takes a firm touch", true, curve == SynthAudioProcessor::hardCurve);
    menu.addSeparator();
    menu.addSectionHeader("The last second");
    menu.addItem(4, cpuSummary(synth) + " of the time", false, false);
    menu.addItem(5, "This computer: " + workers.cpu().describe() + "; " + juce::String(workers.workerCount())
                        + (workers.workerCount() == 1 ? " helper" : " helpers"), false, false);
    juce::Component::SafePointer<juce::Component> safeTarget(&target);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target),
                       [&synth, safeTarget](int chosen)
                       {
                           if (safeTarget == nullptr)
                               return; // the window closed meanwhile
                           if (chosen == 1 && synth.showAudioSettings)
                               synth.showAudioSettings();
                           else if (chosen == 2 || chosen == 3)
                               synth.chooseMultiCore(chosen == 2);
                           else if (chosen >= 6 && chosen <= 8)
                               synth.chooseVelocityCurve(chosen - 6);
                           else if (chosen == 9)
                               askToSaveSound(synth, *safeTarget);
                       });
}

void PanelEditor::askToSaveSound(SynthAudioProcessor&, juce::Component& near)
{
    // The panel's own Save sound box (D417, WP10 chunk 8): it replaces the old window and its "Replace?" window
    auto* board = dynamic_cast<coolsynth::panel::Board*>(&near);
    if (board == nullptr)
        board = near.findParentComponentOfClass<coolsynth::panel::Board>();
    if (board == nullptr)
        if (auto* editor = dynamic_cast<PanelEditor*>(&near))
            board = editor->panelBoard.get();
    if (board != nullptr)
        board->saveSound().show();
}

